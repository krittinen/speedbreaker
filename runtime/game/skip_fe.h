// SpeedBreaker runtime. GPL-3.0-or-later (see COPYING).
//
// Direct race launch: boot straight into a race, skipping the frontend, with
// the game's own SkipFE path (the build's built-in developer shortcut). See
// .github/instructions/direct-race-launch.instructions.md for how it works.
//
// The retail Xbox 360 disc carries five of the GameCube reference's SkipFE*
// config values: the switch, the track number, the lap count, the number of AI
// cars and the player's car key. The 360 QuickGame::HandleSkipFEOptions
// (sub_82473920), which builds the race from SkipFERaceID, also reads
// SkipFETrafficDensity (the race's traffic, percent) and SkipFEDifficulty
// (opponent AI: 0 easy, 1 medium, 2 hard); its cop line is hard-wired to off
// (SetCopsEnabled(false)) and it never sets the race's heat level, while the
// normal Quick Race path (FEDatabase::FillCustomRace, sub_822C4FB8) sets both:
// CopsInRace, and the race's mHeatLevel (GRaceCustom+0x20) from the custom
// race settings' cop density byte. The runtime therefore re-applies those two
// writes to the SkipFE race after sub_82473920 (NFSMW_SKIPFE_COPS,
// NFSMW_SKIPFE_HEAT) and clears ICopMgr::mDisableCops, which the AICopManager
// constructor sets from SkipFE.
// The config values' only writer is the online.cfg text parser (sub_82538C10,
// called only by sub_82538950, which nothing calls), so in the shipped game
// they stay the disc's defaults. The runtime writes the globals itself, from
// NFSMW_SKIPFE* environment variables, before any guest code runs; the game's
// own SkipFE checks then do the rest.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

struct alignas(0x40) PPCContext;  // ppc_context.h (the guest CPU state the hooks get)

namespace game::skip_fe
{
    // The guest globals (.data: every disc lays .data out at the same addresses).
    constexpr uint32_t kSwitch = 0x82A2CD44;          // int SkipFE: non-zero boots into the race
    constexpr uint32_t kRaceId = 0x82A2CD48;          // char[16] SkipFERaceID ("16.2.1", ...): the race to run
    constexpr uint32_t kTrackNumber = 0x828FD2C4;     // int SkipFETrackNumber
    constexpr uint32_t kNumLaps = 0x828FD2DC;         // int SkipFENumLaps
    constexpr uint32_t kNumAICars = 0x82A2CD60;       // int SkipFENumAICars
    constexpr uint32_t kTrafficDensity = 0x82A2CD70;  // int SkipFETrafficDensity: the race's traffic, percent 0..100
    constexpr uint32_t kDifficulty = 0x828FD2EC;      // int SkipFEDifficulty: opponent AI, 0 easy, 1 medium, 2 hard
    constexpr uint32_t kPlayerCar = 0x828FD2C8;       // const char* SkipFEPlayerCar
    constexpr uint32_t kPlayerCarBuffer = 0x82A2D778; // char[64]: where the game copies a car key it sets

    // The race the SkipFE builder created (GRaceDatabase singleton pointer, its mStartupRace at +0x2C)
    // and the gameplay attributes the normal Quick Race path sets on a custom race: CopsInRace (the
    // bool attribute) and ForceHeatLevel (the int the challenge events carry as their forced heat;
    // Black Edition challenge 19.9.70 has 7, its MaxHeatLevel 7.0), plus GRaceCustom::mHeatLevel (+0x20),
    // the race's heat level as FillCustomRace writes it. SetBoolAttribute/SetIntAttribute are the
    // GRaceCustom::SetAttribute overloads FillCustomRace and HandleSkipFEOptions call.
    constexpr uint32_t kRaceDatabase = 0x82A2CB1C;        // GRaceDatabase* the game's race database singleton
    constexpr uint32_t kStartupRace = 0x2C;               // GRaceDatabase::mStartupRace
    constexpr uint32_t kRaceHeatLevel = 0x20;             // GRaceCustom::mHeatLevel (int)
    constexpr uint32_t kAttrCopsInRace = 0x3918E889;      // gameplay::CopsInRace (bool)
    constexpr uint32_t kAttrForceHeatLevel = 0xE4211F4F;  // gameplay::ForceHeatLevel (int)
    constexpr uint32_t kSetBoolAttribute = 0x823563B0;    // GRaceCustom::SetAttribute(Key, const bool&, Key)
    constexpr uint32_t kSetIntAttribute = 0x82356220;     // GRaceCustom::SetAttribute(Key, const int&, Key)
    // GRaceStatus::fObj (the singleton pointer; its mRacerInfo array at +0x20, GRacerInfo stride 0x1A0).
    // The GRacerInfo game-over flag setters each receive the racer's GRacerInfo* in r3; the local
    // player is the first (GRaceStatus + 0x20). NFSMW_BENCHMARK_MODE's race-over exit keys on it.
    // The flag bytes are consecutive, as in the reference's GRacerInfo: +0x1C mKnockedOut
    // (sub_82333DD0 KnockOut), +0x1D mTotalled (sub_82333E90 TotalVehicle), +0x1E mEngineBlown
    // (sub_82334120 BlowEngine), +0x1F mBusted (sub_82333F50 Busted), +0x20 mChallengeComplete
    // (sub_82334010), +0x21 mFinishedRacing (sub_82335150 FinishRace). Each setter returns early
    // when +0x21 (finished) is already set.
    constexpr uint32_t kRaceStatus = 0x82A2CB18;   // GRaceStatus* fObj
    constexpr uint32_t kPlayerRacerInfo = 0x20;    // GRaceStatus::mRacerInfo[0]
    // ICopMgr::mDisableCops: the AICopManager constructor (sub_820EA958) sets it to (SkipFE != 0).
    constexpr uint32_t kDisableCops = 0x82A2BD94;
    // AIPursuit's heat fields (AIPursuit::AIPursuit, sub_82113A10): mBaseHeat, mMaximumHeat and
    // mHeatScale. Its OnTask clamps the player's pursuit heat to [mBaseHeat, mMaximumHeat]; for a
    // quick race the constructor hard-wires 1.0 / 5.0 (the GC source's kRaceContext_QuickRace &&
    // !IsChallengeRace branch), which drops a heat-7 race to 5 on the first update.
    constexpr uint32_t kPursuitBaseHeat = 0xE4;   // float mBaseHeat
    constexpr uint32_t kPursuitMaxHeat = 0xE8;    // float mMaximumHeat
    // AIPursuit::mIsPerpBusted (byte, same offset as the reference): set by AIPursuit::OnTask
    // (sub_82117950, the pursuit's per-update step) when the pursued racer is busted. For the
    // player AIPursuit only posts MPerpBusted and never calls GRacerInfo::Busted (only AI racers
    // get that, plus ForceStop), so OnTask watching this byte is the player-arrested hook.
    constexpr uint32_t kPursuitPerpBusted = 0x114;  // bool mIsPerpBusted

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
    constexpr int32_t kDefaultTrafficDensity = 0;  // no traffic
    constexpr int32_t kDefaultDifficulty = 0;      // easy
    constexpr int32_t kMaxTrafficDensity = 100;    // percent: the game clamps the density to 0..1
    constexpr int32_t kMaxDifficulty = 2;          // hard (the game's eOpponentStrength)
    constexpr int32_t kDefaultHeatLevel = 1;       // the heat a quick race with cops starts at (FillCustomRace's default)
    constexpr int32_t kMaxHeatLevel = 7;           // the Black Edition challenge's heat (19.9.70: supercharged Rhino SUVs)
    inline constexpr std::string_view kDefaultPlayerCar = "bmwm3gtre46";

    struct Launch
    {
        bool enabled = false;
        int32_t trackNumber = kDefaultTrackNumber;
        int32_t numLaps = kDefaultNumLaps;
        int32_t numAiCars = kDefaultNumAICars;
        int32_t trafficDensity = kDefaultTrafficDensity;  // NFSMW_SKIPFE_TRAFFIC: the race's traffic, percent 0..100
        int32_t difficulty = kDefaultDifficulty;          // NFSMW_SKIPFE_DIFFICULTY: opponent AI, 0 easy, 1 medium, 2 hard
        bool copsEnabled = false;                         // NFSMW_SKIPFE_COPS: the race has cops
        int32_t heatLevel = kDefaultHeatLevel;            // NFSMW_SKIPFE_HEAT: base heat level with cops, 1..7
        std::string playerCar;  // empty: the disc's own (kDefaultPlayerCar)
        std::string raceId;     // empty: no race built (the game stays in free roam)
        uint32_t seed = kDefaultSeed;  // NFSMW_SKIPFE_SEED: what bRandom is seeded with instead of the ticker
        bool playerAi = false;         // NFSMW_SKIPFE_PLAYER_AI: the player's car is driven by the game's AI
        int32_t playerAiStep = 630;    // NFSMW_SKIPFE_PLAYER_AI_STEP: world step the switch is flipped at
        bool benchmarkMode = false;    // NFSMW_BENCHMARK_MODE: quit the game when the player's race is over (SkipFE only)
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

    inline int32_t Clamp(int32_t value, int32_t low, int32_t high)
    {
        return value < low ? low : (value > high ? high : value);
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
    // integers; NFSMW_SKIPFE_TRAFFIC is the race's traffic in percent (0 to
    // 100, clamped; the default 0 is no traffic) and NFSMW_SKIPFE_DIFFICULTY
    // the opponent AI level (0 easy, 1 medium, 2 hard; clamped; default 0),
    // the two other globals the 360 race builder reads; NFSMW_SKIPFE_COPS
    // (anything non-empty but "0") turns cops on for the race and
    // NFSMW_SKIPFE_HEAT is its base heat level (1 to 7, clamped; default 1;
    // 7 is the Black Edition challenge's heat with supercharged Rhino SUVs);
    // NFSMW_SKIPFE_CAR is a
    // car key from the game's car list (such as
    // bmwm3gtre46), cut to 63 characters; NFSMW_SKIPFE_RACE is a race id from
    // the game's race list (an event id such as "16.2.1" or "3.1.1", cut to 15
    // characters; without it the game builds no race and stays in free roam);
    // NFSMW_SKIPFE_SEED (decimal or 0x hex) is what bRandom is seeded with
    // instead of the ticker, so a direct-launch race repeats every run (default
    // kDefaultSeed). NFSMW_SKIPFE_PLAYER_AI=1 hands the player's car to the
    // game's own AI driver (with NFSMW_SKIPFE_AI=3 the race is four AI cars);
    // NFSMW_SKIPFE_PLAYER_AI_STEP is the race world step it happens at (default
    // 630, just after the staged start, ~10 s into the world);
    // NFSMW_BENCHMARK_MODE (anything non-empty but "0") makes the game quit
    // cleanly (the window-close path) 5 s after the player's race is over: the
    // racer finishes (GRacerInfo::FinishRace, sub_82335150), is knocked out,
    // totalled or blows its engine (the GRacerInfo flag setters), or is busted
    // by the police (AIPursuit::OnTask, sub_82117950, setting mIsPerpBusted).
    // The delay shows the race over / busted screen; it only applies with
    // NFSMW_SKIPFE on.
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
        if (const char* v = std::getenv("NFSMW_SKIPFE_TRAFFIC"))
        {
            int32_t density;
            if (ParseInt(v, density))
                launch.trafficDensity = Clamp(density, 0, kMaxTrafficDensity);
        }
        if (const char* v = std::getenv("NFSMW_SKIPFE_DIFFICULTY"))
        {
            int32_t difficulty;
            if (ParseInt(v, difficulty))
                launch.difficulty = Clamp(difficulty, 0, kMaxDifficulty);
        }
        if (const char* v = std::getenv("NFSMW_SKIPFE_COPS"))
            launch.copsEnabled = v[0] != '\0' && std::strcmp(v, "0") != 0;
        if (const char* v = std::getenv("NFSMW_SKIPFE_HEAT"))
        {
            int32_t heat;
            if (ParseInt(v, heat))
                launch.heatLevel = Clamp(heat, 1, kMaxHeatLevel);
        }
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
        if (const char* v = std::getenv("NFSMW_BENCHMARK_MODE"))
            launch.benchmarkMode = v[0] != '\0' && std::strcmp(v, "0") != 0;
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

    // Called from the sub_82473920 (QuickGame::HandleSkipFEOptions) hook after the game
    // built the SkipFE race: with NFSMW_SKIPFE_COPS, does what FillCustomRace does for a
    // quick race with cops (CopsInRace = true, ForceHeatLevel = heat, mHeatLevel = heat).
    void AfterRaceBuilt(PPCContext& ctx, uint8_t* base);

    // Called from the sub_820EA958 (AICopManager constructor) hook after the game's own:
    // with NFSMW_SKIPFE_COPS, clears ICopMgr::mDisableCops (the constructor sets it from
    // SkipFE, which retail hard-wires to 1).
    void AfterCopManagerConstruct();

    // Called from the sub_82113A10 (AIPursuit constructor) hook after the game's own: with
    // NFSMW_SKIPFE_COPS, raises the new pursuit's mBaseHeat to the race's heat and its
    // mMaximumHeat to at least that, so the quick-race 1..5 clamp does not pull heat 7 down to 5.
    void AfterPursuitConstructed(uint8_t* base, uint32_t pursuit);

    // Called from the sub_82335150 (GRacerInfo::FinishRace) hook after the game's own: with
    // NFSMW_BENCHMARK_MODE, when the finishing racer is the player (GRaceStatus + 0x20), waits 5 s
    // (the race over screen) then asks the runtime to quit through the clean window-close path.
    void AfterRacerFinished(uint8_t* base, uint32_t racerInfo);

    // Called from the GRacerInfo flag-setter hooks (KnockOut sub_82333DD0, TotalVehicle
    // sub_82333E90, BlowEngine sub_82334120, Busted sub_82333F50) after the game's own, with the
    // racer's GRacerInfo* and what happened: with NFSMW_BENCHMARK_MODE, the player's racer
    // going out this way waits 5 s then quits like AfterRacerFinished.
    void AfterPlayerRacerOut(uint8_t* base, uint32_t racerInfo, const char* reason);

    // Called from the sub_82117950 (AIPursuit::OnTask) hook after the game's own, with the
    // pursuit (r3): with NFSMW_BENCHMARK_MODE, mIsPerpBusted (+0x114) set (the police caught
    // the player) waits 5 s then quits like AfterRacerFinished.
    void AfterPursuitTask(uint8_t* base, uint32_t pursuit);
}
