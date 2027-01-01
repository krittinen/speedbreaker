// SpeedBreaker runtime. GPL-3.0-or-later (see COPYING). See input_step.h.
//
// The 360's frame update (sub_823AFE20, and the no-world variant sub_823AFD18) starts with the
// input system's update, sub_823A2F90(registry): it ticks every registered input device
// (sub_823A2F30, virtual +0x10), XInput among them (sub_823A4050 -> sub_823A3D18 -> the XInput
// manager sub_8261BBA0, which polls XamInputGetState and writes the device state), and updates the
// action queues. Only then does the world stepper (sub_823A2348) run its steps; each step's
// InputPlayer::FetchInput (sub_82410B90) drains the queue. The pad is polled once there, so a
// frame that runs two or more steps (a hitch, Frame Rate 30, a catch-up) runs every one of them
// on the frame's one sample.
//
// A drive recorded that way does not replay when frame pacing differs: step S took the sample of
// its frame's first step, not the pad recorded at S. Here the game's input update runs again
// after every step that has another step following it in the same frame, polling for that next
// step (hid/inputstep::PollingStep tells hid/input.cpp which step Read is for). Every step then
// has its own update before it, as in a frame that runs one step, whatever the frame rate.
#include <stdafx.h>
#include "input_step.h"
#include "input_record.h"

#include <cpu/caller_register.h>
#include <kernel/function.h>
#include <region/region.h>

namespace
{
    // The input system's registry: what sub_823A2AC8 returns and sub_823A2F90 takes, kept from
    // the game's own call of it.
    std::atomic<uint32_t> s_registry{ 0 };

    // The step an injected input update polls for; -1 outside one.
    thread_local int64_t t_pollingStep = -1;

    // NFSMW_INPUT_TRACE=1: diagnostic for a replay that diverges from its recording. Logs the
    // input update ('f' at a frame's start, 'i' injected), each step boundary ('s', after the
    // step's tasks) and the RNG states: bRandom 0x829043AC and SimRandom's 0x828FB91C,
    // 0x828FB920. The pads polled are logged too (input.cpp's `ipoll`). Compared step by step
    // between two runs this says whether the pads matched, whether the step injections ran, and
    // at which step the random streams part (inside a step, or between steps in the frame's
    // other services).
    const bool s_trace = [] {
        const char* v = std::getenv("NFSMW_INPUT_TRACE");
        return v && v[0] == '1';
    }();

    uint64_t s_traceFrame = 0;

    // Every vehicle the game lists (0x82C84D3C): its object address, its ids (+48, +148), position
    // and third axis row from its body matrix (+52, or the cached copy at +816), as raw hex
    // floats. Compared step by step between a recording and its playback this finds the first step
    // the simulation parts.
    void TraceVehicles()
    {
        uint8_t* const base = g_memory.base;
        const uint32_t items = PPC_LOAD_U32(0x82C84D3Cu), count = PPC_LOAD_U32(0x82C84D44u);
        char line[2048];
        int used = snprintf(line, sizeof(line), "[input] itrace v count=%u", count < 64 ? count : 64);
        if (items && count < 64)
        {
            for (uint32_t i = 0; i < count && used > 0 && size_t(used) + 96 < sizeof(line); i++)
            {
                const uint32_t object = PPC_LOAD_U32(items + i * 4);
                if (!object)
                    continue;
                const uint32_t matrix = PPC_LOAD_U32(object + 52) ? PPC_LOAD_U32(object + 52) : object + 816;
                used += snprintf(line + used, sizeof(line) - size_t(used), " %08X:%08X:%08X:%08X,%08X,%08X,%08X,%08X,%08X", object,
                    PPC_LOAD_U32(object + 48), PPC_LOAD_U32(object + 148), PPC_LOAD_U32(matrix + 48), PPC_LOAD_U32(matrix + 52),
                    PPC_LOAD_U32(matrix + 56), PPC_LOAD_U32(matrix + 32), PPC_LOAD_U32(matrix + 36), PPC_LOAD_U32(matrix + 40));
            }
        }
        fprintf(stderr, "%s\n", line);
    }

    void TraceRng(char kind, uint64_t frame, int64_t step, uint32_t remaining)
    {
        uint8_t* const base = g_memory.base;
        fprintf(stderr, "[input] itrace %c frame=%llu step=%lld rem=%u bR=%08X sF=%08X sR=%08X\n", kind, (unsigned long long)frame,
            (long long)step, unsigned(remaining), PPC_LOAD_U32(region::Addr(0x829043ACu)), PPC_LOAD_U32(region::Addr(0x828FB91Cu)),
            PPC_LOAD_U32(region::Addr(0x828FB920u)));
        if (kind != 'i')
            TraceVehicles();
    }
}

namespace hid::inputstep
{
    int64_t PollingStep()
    {
        return t_pollingStep;
    }
}

// sub_823A2F90(registry): the input system's per-frame update, at the start of every frame.
SB_HOOK(sub_823A2F90)
{
    if (ctx.r3.u32 != 0)
        s_registry.store(ctx.r3.u32, std::memory_order_relaxed);
    if (s_trace)
    {
        if (t_pollingStep >= 0)
            TraceRng('i', s_traceFrame, t_pollingStep, 0);
        else
        {
            s_traceFrame++;
            const uint32_t stepper = PPC_LOAD_U32(0x82A2CB6C);
            TraceRng('f', s_traceFrame, stepper ? int64_t(PPC_LOAD_U32(stepper + 40)) : -1, 0);
        }
    }
    SB_ORIGINAL(sub_823A2F90)(ctx, base);
}

// sub_8239F140: the deferred callback pump. The step runner (sub_823A20C0) calls it at the end of
// every world step (`bl 0x8239f140`, lr 0x823A2198, r28 = steps left including this one, r30 = the
// stepper) and once after them all; a frame calls it after its services too (other lrs).
SB_HOOK(sub_8239F140)
{
    static const uint32_t kAfterStepPump = region::Addr(0x823A2198u);
    const uint32_t lr = static_cast<uint32_t>(ctx.lr);
    if (lr == kAfterStepPump)
    {
        const uint32_t stepper = SB_CALLER_REGISTER(0x823A2198, r30).u32;
        if (s_trace && stepper != 0)
            TraceRng('s', s_traceFrame, int64_t(PPC_LOAD_U32(stepper + 40)), SB_CALLER_REGISTER(0x823A2198, r28).u32);
        if (SB_CALLER_REGISTER(0x823A2198, r28).u32 > 1 && hid::inputrecord::Driven())
        {
            const uint32_t registry = s_registry.load(std::memory_order_relaxed);
            if (stepper != 0 && registry != 0)
            {
                // The step runner adds one to the stepper's count (stepper + 40) once this pump
                // returns, and the step after this one runs with it: poll for that step.
                const int64_t previous = t_pollingStep;
                t_pollingStep = int64_t(PPC_LOAD_U32(stepper + 40)) + 1;
                GuestToHostFunction<void>(sub_823A2F90, registry);
                t_pollingStep = previous;
            }
        }
    }
    SB_ORIGINAL(sub_8239F140)(ctx, base);
}
