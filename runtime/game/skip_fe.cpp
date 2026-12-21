// SpeedBreaker runtime. GPL-3.0-or-later (see COPYING). See skip_fe.h.
#include <stdafx.h>
#include "skip_fe.h"

#include <kernel/memory.h>
#include <region/region.h>

#include <cstdio>

namespace game::skip_fe
{
    void ApplyAtLaunch()
    {
        const Launch launch = FromEnvironment();
        if (!launch.enabled)
            return;

        *static_cast<be<int32_t>*>(g_memory.Translate(region::Addr(kTrackNumber))) = launch.trackNumber;
        *static_cast<be<int32_t>*>(g_memory.Translate(region::Addr(kNumLaps))) = launch.numLaps;
        *static_cast<be<int32_t>*>(g_memory.Translate(region::Addr(kNumAICars))) = launch.numAiCars;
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

        fprintf(stderr, "[skipfe] direct race launch on: race \"%s\", track %d, %d laps, %d AI cars, player car \"%s\"\n",
            launch.raceId.c_str(), launch.trackNumber, launch.numLaps, launch.numAiCars, car.c_str());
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
