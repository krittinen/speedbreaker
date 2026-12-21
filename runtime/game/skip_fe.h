// SpeedBreaker runtime. GPL-3.0-or-later (see COPYING).
//
// Direct race launch: boot straight into a race, skipping the frontend, with
// the game's own SkipFE path (the build's built-in developer shortcut). See
// .github/instructions/direct-race-launch.instructions.md for how it works.
//
// The retail Xbox 360 disc carries five of the GameCube reference's SkipFE*
// config values: the switch, the track number, the lap count, the number of AI
// cars and the player's car key. Its only writer is the online.cfg text parser
// (sub_82538C10, called only by sub_82538950, which nothing calls), so in the
// shipped game they stay the disc's defaults. The runtime writes the same
// globals itself, from NFSMW_SKIPFE* environment variables, before any guest
// code runs; the game's own SkipFE checks then do the rest.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

namespace game::skip_fe
{
    // The guest globals (.data: every disc lays .data out at the same addresses).
    constexpr uint32_t kSwitch = 0x82A2CD44;          // int SkipFE: non-zero boots into the race
    constexpr uint32_t kRaceId = 0x82A2CD48;          // char[16] SkipFERaceID ("16.2.1", ...): the race to run
    constexpr uint32_t kTrackNumber = 0x828FD2C4;     // int SkipFETrackNumber
    constexpr uint32_t kNumLaps = 0x828FD2DC;         // int SkipFENumLaps
    constexpr uint32_t kNumAICars = 0x82A2CD60;       // int SkipFENumAICars
    constexpr uint32_t kPlayerCar = 0x828FD2C8;       // const char* SkipFEPlayerCar
    constexpr uint32_t kPlayerCarBuffer = 0x82A2D778; // char[64]: where the game copies a car key it sets

    // bToggleAiControl (AIVehicle.cpp in the reference): a byte the player's AIVehicleHuman::Update
    // reads; when set it flips the car to the AI driver (IHumanAI::SetAiControl, AIVehicleRacecar's
    // race goal) and clears the byte. Set once, the player's car races as a fourth AI vehicle.
    constexpr uint32_t kToggleAiControl = 0x82A2BD93;

    // bRandom's state (bDefaultSeed in the reference; the disc holds bDefaultSeed = 0x12345678 there).
    // The game reseeds it once at startup from the ticker (sub_823AF308, called by sub_823AF408),
    // so every launch draws a different sequence: opponent cars and AI choices vary run to run.
    constexpr uint32_t kRandomState = 0x829043AC;
    constexpr uint32_t kDefaultSeed = 0x12345678;

    constexpr size_t kPlayerCarBufferSize = 64;
    constexpr size_t kPlayerCarMaxLength = kPlayerCarBufferSize - 1;  // what the game's parser copies at most
    constexpr size_t kRaceIdBufferSize = 16;         // SkipFERaceID, as in the reference (the block is zeroed to kNumAICars)
    constexpr size_t kRaceIdMaxLength = kRaceIdBufferSize - 1;

    // What the disc's globals hold before anything writes them.
    constexpr int32_t kDefaultTrackNumber = 2000;
    constexpr int32_t kDefaultNumLaps = 2;
    constexpr int32_t kDefaultNumAICars = 0;
    inline constexpr std::string_view kDefaultPlayerCar = "bmwm3gtre46";

    struct Launch
    {
        bool enabled = false;
        int32_t trackNumber = kDefaultTrackNumber;
        int32_t numLaps = kDefaultNumLaps;
        int32_t numAiCars = kDefaultNumAICars;
        std::string playerCar;  // empty: the disc's own (kDefaultPlayerCar)
        std::string raceId;     // empty: no race built (the game stays in free roam)
        uint32_t seed = kDefaultSeed;  // NFSMW_SKIPFE_SEED: what bRandom is seeded with instead of the ticker
        bool playerAi = false;         // NFSMW_SKIPFE_PLAYER_AI: the player's car is driven by the game's AI
        int32_t playerAiStep = 630;    // NFSMW_SKIPFE_PLAYER_AI_STEP: world step the switch is flipped at
    };

    // A decimal integer and nothing else ("-1" to "2147483647"); a value that
    // isn't one is ignored and the default stays.
    inline bool ParseInt(const char* text, int32_t& out)
    {
        if (!text || !*text)
            return false;
        const char* p = text;
        if (*p == '-' || *p == '+')
            p++;
        if (!*p)
            return false;
        for (const char* q = p; *q; q++)
            if (*q < '0' || *q > '9')
                return false;
        char* end = nullptr;
        const long long value = std::strtoll(text, &end, 10);
        if (*end != '\0' || value < INT32_MIN || value > INT32_MAX)
            return false;
        out = int32_t(value);
        return true;
    }

    // A decimal or 0x-prefixed hexadecimal 32-bit value ("0" to "4294967295");
    // anything else is ignored and the default stays.
    inline bool ParseU32(const char* text, uint32_t& out)
    {
        if (!text || !*text)
            return false;
        int base = 10;
        const char* p = text;
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
        {
            base = 16;
            p += 2;
        }
        if (!*p)
            return false;
        for (const char* q = p; *q; q++)
        {
            const char c = *q;
            const bool digit = c >= '0' && c <= '9';
            const bool hex = base == 16 && ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'));
            if (!digit && !hex)
                return false;
        }
        char* end = nullptr;
        const unsigned long long value = std::strtoull(p, &end, base);
        if (*end != '\0' || value > 0xFFFFFFFFull)
            return false;
        out = uint32_t(value);
        return true;
    }

    // bSetRandomSeed(value, &bDefaultSeed) in the reference, which the game runs
    // on the value it seeds with (sub_823AF308): bRandom(1) steps the seed to
    //   next = value ^ 0x1d872b41; temp = next ^ (next >> 5); state = temp ^ next ^ (temp << 27).
    inline uint32_t SeedState(uint32_t value)
    {
        const uint32_t next = value ^ 0x1d872b41u;
        const uint32_t temp = next ^ (next >> 5);
        return temp ^ next ^ (temp << 27);
    }

    // NFSMW_SKIPFE=1 (anything non-empty but "0") turns it on; unset or "0":
    // off, nothing is written. With it on the rest override the disc's
    // defaults: NFSMW_SKIPFE_TRACK, NFSMW_SKIPFE_LAPS and NFSMW_SKIPFE_AI are
    // integers; NFSMW_SKIPFE_CAR is a car key from the game's car list (such as
    // bmwm3gtre46), cut to 63 characters; NFSMW_SKIPFE_RACE is a race id from
    // the game's race list (an event id such as "16.2.1" or "3.1.1", cut to 15
    // characters; without it the game builds no race and stays in free roam);
    // NFSMW_SKIPFE_SEED (decimal or 0x hex) is what bRandom is seeded with
    // instead of the ticker, so a direct-launch race repeats every run (default
    // kDefaultSeed). NFSMW_SKIPFE_PLAYER_AI=1 hands the player's car to the
    // game's own AI driver (with NFSMW_SKIPFE_AI=3 the race is four AI cars);
    // NFSMW_SKIPFE_PLAYER_AI_STEP is the race world step it happens at (default
    // 630, just after the staged start, ~10 s into the world).
    inline Launch FromEnvironment()
    {
        Launch launch;
        const char* on = std::getenv("NFSMW_SKIPFE");
        launch.enabled = on && on[0] != '\0' && std::strcmp(on, "0") != 0;
        if (!launch.enabled)
            return launch;
        if (const char* v = std::getenv("NFSMW_SKIPFE_TRACK"))
            ParseInt(v, launch.trackNumber);
        if (const char* v = std::getenv("NFSMW_SKIPFE_LAPS"))
            ParseInt(v, launch.numLaps);
        if (const char* v = std::getenv("NFSMW_SKIPFE_AI"))
            ParseInt(v, launch.numAiCars);
        if (const char* v = std::getenv("NFSMW_SKIPFE_CAR"); v && *v)
        {
            launch.playerCar = v;
            if (launch.playerCar.size() > kPlayerCarMaxLength)
                launch.playerCar.resize(kPlayerCarMaxLength);
        }
        if (const char* v = std::getenv("NFSMW_SKIPFE_RACE"); v && *v)
        {
            launch.raceId = v;
            if (launch.raceId.size() > kRaceIdMaxLength)
                launch.raceId.resize(kRaceIdMaxLength);
        }
        if (const char* v = std::getenv("NFSMW_SKIPFE_SEED"))
            ParseU32(v, launch.seed);
        if (const char* v = std::getenv("NFSMW_SKIPFE_PLAYER_AI"))
            launch.playerAi = v[0] != '\0' && std::strcmp(v, "0") != 0;
        if (const char* v = std::getenv("NFSMW_SKIPFE_PLAYER_AI_STEP"))
            ParseInt(v, launch.playerAiStep);
        return launch;
    }

    // main.cpp: after the image is loaded and the release is chosen, before the
    // guest thread starts (as black_edition::ApplyAtLaunch).
    void ApplyAtLaunch();

    // The sub_823AF308 hook: after the game has seeded bRandom from the ticker
    // (or a replay's saved value), a direct race launch replaces the state with
    // SeedState(launch.seed) so the run repeats. Without NFSMW_SKIPFE: nothing.
    void AfterGameSeed();

    // Called from the sub_820FFCC8 (AIVehicleHuman::Update, the player's car) hook:
    // with NFSMW_SKIPFE_PLAYER_AI, once the race world's step count reaches
    // playerAiStep, sets kToggleAiControl so that update hands the car to the AI.
    void BeforePlayerUpdate();
}
