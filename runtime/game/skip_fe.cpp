// SpeedBreaker runtime. GPL-3.0-or-later (see COPYING). See skip_fe.h.
#include <stdafx.h>
#include "skip_fe.h"

#include <kernel/heap.h>
#include <kernel/memory.h>
#include <platform/quit_signals.h>
#include <region/region.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

namespace game::skip_fe
{
    namespace
    {
        // NFSMW_BENCHMARK_MODE: how long the race over / busted screen stays up after the player's
        // race is over before the runtime asks the game to quit.
        constexpr int kBenchmarkExitDelaySeconds = 5;

        // The local player's GRacerInfo* (GRaceStatus::mRacerInfo[0]), or 0 before the race exists.
        bool IsPlayerRacerInfo(uint8_t* base, uint32_t racerInfo)
        {
            const uint32_t status = PPC_LOAD_U32(region::Addr(kRaceStatus));
            return status != 0 && racerInfo == status + kPlayerRacerInfo;
        }

        // NFSMW_BENCHMARK_MODE (only with NFSMW_SKIPFE on): the first time the player's race is
        // over (finished, knocked out, totalled, engine blown or busted) logs why and schedules the
        // single quit kBenchmarkExitDelaySeconds later.
        void ScheduleBenchmarkExit(const char* reason)
        {
            static const Launch launch = FromEnvironment();
            if (!launch.enabled || !launch.benchmarkMode)
                return;
            static std::atomic<bool> s_scheduled{false};
            if (s_scheduled.exchange(true, std::memory_order_relaxed))
                return;
            fprintf(stderr, "[skipfe] NFSMW_BENCHMARK_MODE: the player's race is over (%s), quitting in %d s\n", reason, kBenchmarkExitDelaySeconds);
            // The race over / busted screen is shown for a moment first; the host thread only sleeps
            // and asks the main thread's frame loop to leave (quitsignals::Request, the window-close path).
            std::thread([] {
                std::this_thread::sleep_for(std::chrono::seconds(kBenchmarkExitDelaySeconds));
                fprintf(stderr, "[skipfe] NFSMW_BENCHMARK_MODE: %d s after the race ended, quitting\n", kBenchmarkExitDelaySeconds);
                quitsignals::Request();
            }).detach();
        }

        // A guest function, by the running release's address (as quick_race_cops.cpp).
        void CallGuest(PPCContext& ctx, uint8_t* base, uint32_t guest)
        {
            g_memory.FindFunction(guest)(ctx, base);
        }

        // Guest memory for the attribute setters' value arguments (a bool and an int).
        std::atomic<uint32_t> s_valueBuffer{0};

        uint32_t ValueBuffer()
        {
            uint32_t buffer = s_valueBuffer.load(std::memory_order_acquire);
            if (buffer)
                return buffer;
            void* host = g_userHeap.Alloc(8);
            if (!host)
                return 0;
            buffer = g_memory.MapVirtual(host);
            *static_cast<be<uint32_t>*>(g_memory.Translate(buffer)) = 0;
            *static_cast<be<uint32_t>*>(g_memory.Translate(buffer + 4)) = 0;
            s_valueBuffer.store(buffer, std::memory_order_release);
            return buffer;
        }
    }

    void ApplyAtLaunch()
    {
        const Launch launch = FromEnvironment();
        if (!launch.enabled)
            return;

        *static_cast<be<int32_t>*>(g_memory.Translate(region::Addr(kTrackNumber))) = launch.trackNumber;
        *static_cast<be<int32_t>*>(g_memory.Translate(region::Addr(kNumLaps))) = launch.numLaps;
        *static_cast<be<int32_t>*>(g_memory.Translate(region::Addr(kNumAICars))) = launch.numAiCars;
        *static_cast<be<int32_t>*>(g_memory.Translate(region::Addr(kTrafficDensity))) = launch.trafficDensity;
        *static_cast<be<int32_t>*>(g_memory.Translate(region::Addr(kDifficulty))) = launch.difficulty;
        if (!launch.raceId.empty())
        {
            // The game's QuickGame start builds its race from this id
            // (sub_82473920: GetRaceFromName -> AllocCustomRace); empty, it
            // goes into free roam instead.
            char* id = static_cast<char*>(g_memory.Translate(region::Addr(kRaceId)));
            std::memset(id, 0, kRaceIdBufferSize);
            std::memcpy(id, launch.raceId.data(), launch.raceId.size());
        }
        const std::string car = launch.playerCar.empty() ? std::string(kDefaultPlayerCar) : launch.playerCar;
        if (!launch.playerCar.empty())
        {
            // As the game's config parser does: the name into its own buffer,
            // the pointer then naming that.
            const uint32_t buffer = region::Addr(kPlayerCarBuffer);
            char* name = static_cast<char*>(g_memory.Translate(buffer));
            std::memset(name, 0, kPlayerCarBufferSize);
            std::memcpy(name, car.data(), car.size());
            *static_cast<be<uint32_t>*>(g_memory.Translate(region::Addr(kPlayerCar))) = buffer;
        }
        *static_cast<be<int32_t>*>(g_memory.Translate(region::Addr(kSwitch))) = 1;

        fprintf(stderr, "[skipfe] direct race launch on: race \"%s\", track %d, %d laps, %d AI cars, traffic %d%%, difficulty %d, cops %s, heat %d, player car \"%s\"\n",
            launch.raceId.c_str(), launch.trackNumber, launch.numLaps, launch.numAiCars, launch.trafficDensity, launch.difficulty,
            launch.copsEnabled ? "on" : "off", launch.heatLevel, car.c_str());
    }

    void AfterGameSeed()
    {
        const Launch launch = FromEnvironment();
        if (!launch.enabled)
            return;
        const uint32_t state = SeedState(launch.seed);
        *static_cast<be<uint32_t>*>(g_memory.Translate(region::Addr(kRandomState))) = state;
        fprintf(stderr, "[skipfe] bRandom seeded with 0x%08X (state 0x%08X), not the ticker: runs repeat\n",
            launch.seed, state);
    }

    void BeforePlayerUpdate()
    {
        static const Launch launch = FromEnvironment();
        if (!launch.enabled || !launch.playerAi)
            return;
        static bool s_done = false;
        if (s_done)
            return;
        uint8_t* const base = g_memory.base;
        const uint32_t stepper = PPC_LOAD_U32(0x82A2CB6Cu);
        const uint32_t step = stepper ? PPC_LOAD_U32(stepper + 40) : 0;
        if (int32_t(step) < launch.playerAiStep)
            return;
        *static_cast<be<uint8_t>*>(g_memory.Translate(region::Addr(kToggleAiControl))) = 1;
        s_done = true;
        fprintf(stderr, "[skipfe] player car handed to the game's AI driver at world step %u\n", step);
    }

    void AfterRaceBuilt(PPCContext& ctx, uint8_t* base)
    {
        static const Launch launch = FromEnvironment();
        if (!launch.enabled || !launch.copsEnabled)
            return;
        const uint32_t database = PPC_LOAD_U32(region::Addr(kRaceDatabase));
        const uint32_t race = database ? PPC_LOAD_U32(database + kStartupRace) : 0;
        if (!race)
        {
            fprintf(stderr, "[skipfe] cops on, but no SkipFE race was built to give them to\n");
            return;
        }
        const uint32_t values = ValueBuffer();
        if (!values)
            return;
        const uint64_t lr = ctx.lr;

        // GRaceCustom::SetAttribute(CopsInRace, true): the call FillCustomRace makes for a quick race with cops.
        PPC_STORE_U8(values, 1);
        ctx.r3.u64 = race;
        ctx.r4.u64 = kAttrCopsInRace;
        ctx.r5.u64 = values;
        ctx.r6.u64 = 0;
        CallGuest(ctx, base, region::Addr(kSetBoolAttribute));

        // GRaceCustom::SetAttribute(ForceHeatLevel, heat): what a challenge event carries as its forced heat
        // (the Black Edition challenge 19.9.70 has 7), and mHeatLevel: FillCustomRace's race heat.
        PPC_STORE_U32(values + 4, static_cast<uint32_t>(launch.heatLevel));
        ctx.r3.u64 = race;
        ctx.r4.u64 = kAttrForceHeatLevel;
        ctx.r5.u64 = values + 4;
        ctx.r6.u64 = 0;
        CallGuest(ctx, base, region::Addr(kSetIntAttribute));
        PPC_STORE_U32(race + kRaceHeatLevel, static_cast<uint32_t>(launch.heatLevel));
        ctx.lr = lr;

        fprintf(stderr, "[skipfe] cops on, heat %d: race 0x%08X has CopsInRace true, ForceHeatLevel %d, mHeatLevel %d\n",
            launch.heatLevel, race, launch.heatLevel, launch.heatLevel);
    }

    void AfterCopManagerConstruct()
    {
        static const Launch launch = FromEnvironment();
        if (!launch.enabled || !launch.copsEnabled)
            return;
        static bool s_cleared = false;
        if (s_cleared)
            return;
        s_cleared = true;
        *static_cast<be<uint32_t>*>(g_memory.Translate(region::Addr(kDisableCops))) = 0;
        fprintf(stderr, "[skipfe] AICopManager built with cops disabled (SkipFE): mDisableCops cleared for the cops-on race\n");
    }

    void AfterPursuitConstructed(uint8_t* base, uint32_t pursuit)
    {
        static const Launch launch = FromEnvironment();
        if (!launch.enabled || !launch.copsEnabled || !pursuit)
            return;
        // A quick race's pursuit normally clamps heat to 1.0..5.0 (AIPursuit ctor); the race's own
        // heat (NFSMW_SKIPFE_HEAT) replaces the base, and the maximum is raised to it when lower
        // (so heat 7 stays 7; heat 1..5 keeps the normal 5.0 ceiling).
        const float heat = static_cast<float>(launch.heatLevel);
        const uint32_t heatBits = std::bit_cast<uint32_t>(heat);
        const float wasMaximum = std::bit_cast<float>(PPC_LOAD_U32(pursuit + kPursuitMaxHeat));
        PPC_STORE_U32(pursuit + kPursuitBaseHeat, heatBits);
        const float maximum = wasMaximum < heat ? heat : wasMaximum;
        PPC_STORE_U32(pursuit + kPursuitMaxHeat, std::bit_cast<uint32_t>(maximum));
        fprintf(stderr, "[skipfe] AIPursuit built: pursuit heat base %.0f, maximum %.0f (was %.0f)\n", heat, maximum, wasMaximum);
    }

    void AfterRacerFinished(uint8_t* base, uint32_t racerInfo)
    {
        static const Launch launch = FromEnvironment();
        if (!launch.enabled || !launch.benchmarkMode || !IsPlayerRacerInfo(base, racerInfo))
            return;
        ScheduleBenchmarkExit("finished");
    }

    void AfterPlayerRacerOut(uint8_t* base, uint32_t racerInfo, const char* reason)
    {
        static const Launch launch = FromEnvironment();
        if (!launch.enabled || !launch.benchmarkMode || !IsPlayerRacerInfo(base, racerInfo))
            return;
        ScheduleBenchmarkExit(reason);
    }

    void AfterPursuitTask(uint8_t* base, uint32_t pursuit)
    {
        static const Launch launch = FromEnvironment();
        if (!launch.enabled || !launch.benchmarkMode || !pursuit)
            return;
        if (PPC_LOAD_U8(pursuit + kPursuitPerpBusted) == 0)
            return;
        ScheduleBenchmarkExit("busted");
    }
}

// The game's bRandom seeding (bSetRandomSeed(bGetTicker() + 0x12345678, &bDefaultSeed)
// in the reference), called once by the whole-game init sub_823AF408. Default: the game's
// own (ticker) seed; direct race launch: a fixed seed, so opponent cars and AI draws do
// not change between runs.
SB_HOOK(sub_823AF308)
{
    SB_ORIGINAL(sub_823AF308)(ctx, base);
    game::skip_fe::AfterGameSeed();
}

// AIVehicleHuman::Update(float), the player's car: before the original runs, set the game's AI
// control toggle once (NFSMW_SKIPFE_PLAYER_AI; see BeforePlayerUpdate).
SB_HOOK(sub_820FFCC8)
{
    game::skip_fe::BeforePlayerUpdate();
    SB_ORIGINAL(sub_820FFCC8)(ctx, base);
}

// QuickGame::HandleSkipFEOptions (sub_82473920): after the game built the SkipFE race, turn its
// cops on and set its heat (NFSMW_SKIPFE_COPS, NFSMW_SKIPFE_HEAT; see AfterRaceBuilt).
SB_HOOK(sub_82473920)
{
    SB_ORIGINAL(sub_82473920)(ctx, base);
    game::skip_fe::AfterRaceBuilt(ctx, base);
}

// AICopManager's constructor (sub_820EA958): the retail build sets ICopMgr::mDisableCops from
// SkipFE, which would keep the cops-off race's cops off; with cops on, clear it again.
SB_HOOK(sub_820EA958)
{
    SB_ORIGINAL(sub_820EA958)(ctx, base);
    game::skip_fe::AfterCopManagerConstruct();
}

// AIPursuit's constructor (sub_82113A10): a quick race's pursuit hard-wires base/max heat 1.0/5.0,
// which pulls a heat-7 race down to 5 on the first update; with cops on, give it the race's heat.
SB_HOOK(sub_82113A10)
{
    const uint32_t pursuit = ctx.r3.u32;
    SB_ORIGINAL(sub_82113A10)(ctx, base);
    game::skip_fe::AfterPursuitConstructed(base, pursuit);
}

// GRacerInfo::FinishRace (sub_82335150), called for the finishing racer with its GRacerInfo* (r3):
// the race script's NotifyRaceFinished and GRaceStatus's own update path both come through here.
// With NFSMW_BENCHMARK_MODE, the player's racer finishing quits the game 5 s later (AfterRacerFinished).
SB_HOOK(sub_82335150)
{
    const uint32_t racerInfo = ctx.r3.u32;
    SB_ORIGINAL(sub_82335150)(ctx, base);
    game::skip_fe::AfterRacerFinished(base, racerInfo);
}

// GRacerInfo's game-over flag setters, each taking a racer's GRacerInfo* in r3: KnockOut
// (sub_82333DD0, +0x1C), TotalVehicle (sub_82333E90, +0x1D), BlowEngine (sub_82334120, +0x1E) and
// Busted (sub_82333F50, +0x1F). With NFSMW_BENCHMARK_MODE the player's racer going out this way
// quits the game 5 s later (AfterPlayerRacerOut).
SB_HOOK(sub_82333DD0)
{
    const uint32_t racerInfo = ctx.r3.u32;
    SB_ORIGINAL(sub_82333DD0)(ctx, base);
    game::skip_fe::AfterPlayerRacerOut(base, racerInfo, "knocked out");
}

SB_HOOK(sub_82333E90)
{
    const uint32_t racerInfo = ctx.r3.u32;
    SB_ORIGINAL(sub_82333E90)(ctx, base);
    game::skip_fe::AfterPlayerRacerOut(base, racerInfo, "car totalled");
}

SB_HOOK(sub_82334120)
{
    const uint32_t racerInfo = ctx.r3.u32;
    SB_ORIGINAL(sub_82334120)(ctx, base);
    game::skip_fe::AfterPlayerRacerOut(base, racerInfo, "engine blown");
}

SB_HOOK(sub_82333F50)
{
    const uint32_t racerInfo = ctx.r3.u32;
    SB_ORIGINAL(sub_82333F50)(ctx, base);
    game::skip_fe::AfterPlayerRacerOut(base, racerInfo, "busted");
}

// AIPursuit::OnTask (sub_82117950), the pursuit's per-update step. For the player AIPursuit only
// posts MPerpBusted and sets mIsPerpBusted (never GRacerInfo::Busted, which is for AI racers), so
// with NFSMW_BENCHMARK_MODE this byte going set is the player-busted game-over hook.
SB_HOOK(sub_82117950)
{
    const uint32_t pursuit = ctx.r3.u32;
    SB_ORIGINAL(sub_82117950)(ctx, base);
    game::skip_fe::AfterPursuitTask(base, pursuit);
}
