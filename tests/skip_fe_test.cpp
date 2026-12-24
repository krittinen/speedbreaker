// Tests for the direct race launch's launch values (game/skip_fe.h, header
// part): the NFSMW_SKIPFE* environment variables against the disc's defaults.
// Header only; no SDL. From the repo root:
//   clang++ -std=c++20 -O2 -Iruntime tests/skip_fe_test.cpp -o build/skip_fe_test && build/skip_fe_test
#include <game/skip_fe.h>

#include <cstdio>
#include <cstdlib>
#include <string>

static int g_failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { g_failures++; printf("  FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

namespace
{
    using namespace game::skip_fe;

    void SetEnv(const char* name, const char* value)
    {
#ifdef _WIN32
        _putenv_s(name, value ? value : "");
#else
        if (value)
            setenv(name, value, 1);
        else
            unsetenv(name);
#endif
    }

    void ClearEnv()
    {
        SetEnv("NFSMW_SKIPFE", nullptr);
        SetEnv("NFSMW_SKIPFE_TRACK", nullptr);
        SetEnv("NFSMW_SKIPFE_LAPS", nullptr);
        SetEnv("NFSMW_SKIPFE_AI", nullptr);
        SetEnv("NFSMW_SKIPFE_TRAFFIC", nullptr);
        SetEnv("NFSMW_SKIPFE_DIFFICULTY", nullptr);
        SetEnv("NFSMW_SKIPFE_COPS", nullptr);
        SetEnv("NFSMW_SKIPFE_HEAT", nullptr);
        SetEnv("NFSMW_SKIPFE_CAR", nullptr);
        SetEnv("NFSMW_SKIPFE_RACE", nullptr);
        SetEnv("NFSMW_SKIPFE_SEED", nullptr);
        SetEnv("NFSMW_BENCHMARK_MODE", nullptr);
    }
}

int main()
{
    // Unset: off, the disc's defaults.
    ClearEnv();
    {
        const Launch l = FromEnvironment();
        CHECK(!l.enabled, "off without NFSMW_SKIPFE");
        CHECK(l.trackNumber == 2000 && l.numLaps == 2 && l.numAiCars == 0 && l.playerCar.empty(), "disc defaults");
    }

    // The other variables alone don't turn it on; NFSMW_SKIPFE=0 is off.
    SetEnv("NFSMW_SKIPFE_TRACK", "1234");
    SetEnv("NFSMW_SKIPFE_CAR", "cobaltss");
    CHECK(!FromEnvironment().enabled, "parameters alone don't enable");
    SetEnv("NFSMW_SKIPFE", "0");
    CHECK(!FromEnvironment().enabled, "NFSMW_SKIPFE=0 is off");
    ClearEnv();

    // On with no overrides: the disc's defaults.
    SetEnv("NFSMW_SKIPFE", "1");
    {
        const Launch l = FromEnvironment();
        CHECK(l.enabled, "NFSMW_SKIPFE=1 enables");
        CHECK(l.trackNumber == 2000 && l.numLaps == 2 && l.numAiCars == 0 && l.playerCar.empty(), "defaults kept");
    }

    // Every override read.
    SetEnv("NFSMW_SKIPFE_TRACK", "1001");
    SetEnv("NFSMW_SKIPFE_LAPS", "5");
    SetEnv("NFSMW_SKIPFE_AI", "3");
    SetEnv("NFSMW_SKIPFE_CAR", "cobaltss");
    {
        const Launch l = FromEnvironment();
        CHECK(l.enabled, "still on");
        CHECK(l.trackNumber == 1001, "track %d", l.trackNumber);
        CHECK(l.numLaps == 5, "laps %d", l.numLaps);
        CHECK(l.numAiCars == 3, "AI %d", l.numAiCars);
        CHECK(l.playerCar == "cobaltss", "car \"%s\"", l.playerCar.c_str());
    }

    // Values that aren't integers are ignored; a negative integer is taken.
    SetEnv("NFSMW_SKIPFE_TRACK", "-5");
    SetEnv("NFSMW_SKIPFE_LAPS", "12x");
    SetEnv("NFSMW_SKIPFE_AI", "");
    {
        const Launch l = FromEnvironment();
        CHECK(l.trackNumber == -5, "negative track %d", l.trackNumber);
        CHECK(l.numLaps == 2, "bad laps keep the default, got %d", l.numLaps);
        CHECK(l.numAiCars == 0, "empty AI keeps the default, got %d", l.numAiCars);
    }
    SetEnv("NFSMW_SKIPFE_LAPS", "99999999999");
    CHECK(FromEnvironment().numLaps == 2, "overflow keeps the default");
    SetEnv("NFSMW_SKIPFE_LAPS", " 7");
    CHECK(FromEnvironment().numLaps == 2, "leading space is not an integer");

    // An empty car key keeps the disc's car; a long one is cut to 63 characters.
    SetEnv("NFSMW_SKIPFE_CAR", "");
    CHECK(FromEnvironment().playerCar.empty(), "empty car keeps the default");
    const std::string longCar(80, 'a');
    SetEnv("NFSMW_SKIPFE_CAR", longCar.c_str());
    CHECK(FromEnvironment().playerCar == std::string(63, 'a'), "cut to 63 characters, got %zu", FromEnvironment().playerCar.size());

    // The race id is optional (empty: no race built, free roam); a long one is cut to 15 characters.
    ClearEnv();
    SetEnv("NFSMW_SKIPFE", "1");
    CHECK(FromEnvironment().raceId.empty(), "no race id by default");
    SetEnv("NFSMW_SKIPFE_RACE", "16.2.1");
    CHECK(FromEnvironment().raceId == "16.2.1", "race id \"%s\"", FromEnvironment().raceId.c_str());
    const std::string longRace(40, '9');
    SetEnv("NFSMW_SKIPFE_RACE", longRace.c_str());
    CHECK(FromEnvironment().raceId == std::string(15, '9'), "cut to 15 characters, got %zu", FromEnvironment().raceId.size());
    SetEnv("NFSMW_SKIPFE_RACE", "");
    CHECK(FromEnvironment().raceId.empty(), "empty race id means none");

    // The bRandom seed: the fixed default, then NFSMW_SKIPFE_SEED in decimal or 0x hex.
    CHECK(FromEnvironment().seed == kDefaultSeed, "default seed 0x%08X", FromEnvironment().seed);
    SetEnv("NFSMW_SKIPFE_SEED", "305419896");
    CHECK(FromEnvironment().seed == 0x12345678u, "decimal seed 0x%08X", FromEnvironment().seed);
    SetEnv("NFSMW_SKIPFE_SEED", "0xC0FFEE");
    CHECK(FromEnvironment().seed == 0xC0FFEEu, "hex seed 0x%08X", FromEnvironment().seed);
    SetEnv("NFSMW_SKIPFE_SEED", "0xFFFFFFFF");
    CHECK(FromEnvironment().seed == 0xFFFFFFFFu, "max seed 0x%08X", FromEnvironment().seed);
    SetEnv("NFSMW_SKIPFE_SEED", "0");
    CHECK(FromEnvironment().seed == 0u, "zero is a seed");
    SetEnv("NFSMW_SKIPFE_SEED", "0x100000000");
    CHECK(FromEnvironment().seed == kDefaultSeed, "above 32 bits keeps the default");
    SetEnv("NFSMW_SKIPFE_SEED", "0x");
    CHECK(FromEnvironment().seed == kDefaultSeed, "bare 0x keeps the default");
    SetEnv("NFSMW_SKIPFE_SEED", "-1");
    CHECK(FromEnvironment().seed == kDefaultSeed, "negative keeps the default");
    SetEnv("NFSMW_SKIPFE_SEED", "12z");
    CHECK(FromEnvironment().seed == kDefaultSeed, "trailing junk keeps the default");
    ClearEnv();

    // Traffic and difficulty: the other two globals the 360 SkipFE race builder reads.
    ClearEnv();
    SetEnv("NFSMW_SKIPFE", "1");
    {
        const Launch l = FromEnvironment();
        CHECK(l.trafficDensity == 0 && l.difficulty == 0, "no traffic, easy by default: %d, %d", l.trafficDensity, l.difficulty);
    }
    SetEnv("NFSMW_SKIPFE_TRAFFIC", "35");
    SetEnv("NFSMW_SKIPFE_DIFFICULTY", "2");
    {
        const Launch l = FromEnvironment();
        CHECK(l.trafficDensity == 35, "traffic %d", l.trafficDensity);
        CHECK(l.difficulty == 2, "difficulty %d", l.difficulty);
    }
    SetEnv("NFSMW_SKIPFE_TRAFFIC", "100");
    SetEnv("NFSMW_SKIPFE_DIFFICULTY", "1");
    {
        const Launch l = FromEnvironment();
        CHECK(l.trafficDensity == 100, "traffic 100%%: %d", l.trafficDensity);
        CHECK(l.difficulty == 1, "medium %d", l.difficulty);
    }
    // Out of range values are clamped; a value that isn't an integer is ignored.
    SetEnv("NFSMW_SKIPFE_TRAFFIC", "250");
    SetEnv("NFSMW_SKIPFE_DIFFICULTY", "9");
    {
        const Launch l = FromEnvironment();
        CHECK(l.trafficDensity == 100, "traffic clamped to 100, got %d", l.trafficDensity);
        CHECK(l.difficulty == 2, "difficulty clamped to 2, got %d", l.difficulty);
    }
    SetEnv("NFSMW_SKIPFE_TRAFFIC", "-4");
    SetEnv("NFSMW_SKIPFE_DIFFICULTY", "-1");
    {
        const Launch l = FromEnvironment();
        CHECK(l.trafficDensity == 0, "traffic clamped to 0, got %d", l.trafficDensity);
        CHECK(l.difficulty == 0, "difficulty clamped to 0, got %d", l.difficulty);
    }
    SetEnv("NFSMW_SKIPFE_TRAFFIC", "40x");
    SetEnv("NFSMW_SKIPFE_DIFFICULTY", "");
    {
        const Launch l = FromEnvironment();
        CHECK(l.trafficDensity == 0 && l.difficulty == 0, "bad values keep the defaults: %d, %d", l.trafficDensity, l.difficulty);
    }
    // Parameters alone don't turn a direct launch on; with it off they don't apply.
    ClearEnv();
    SetEnv("NFSMW_SKIPFE_TRAFFIC", "40");
    SetEnv("NFSMW_SKIPFE_DIFFICULTY", "2");
    {
        const Launch l = FromEnvironment();
        CHECK(!l.enabled, "traffic and difficulty alone don't enable");
        CHECK(l.trafficDensity == 0 && l.difficulty == 0, "off keeps the defaults: %d, %d", l.trafficDensity, l.difficulty);
    }
    ClearEnv();

    // Cops and heat: off and heat 1 by default; NFSMW_SKIPFE_COPS turns cops on, NFSMW_SKIPFE_HEAT sets the heat level.
    ClearEnv();
    SetEnv("NFSMW_SKIPFE", "1");
    {
        const Launch l = FromEnvironment();
        CHECK(!l.copsEnabled, "cops off by default");
        CHECK(l.heatLevel == 1, "heat %d", l.heatLevel);
    }
    SetEnv("NFSMW_SKIPFE_COPS", "1");
    SetEnv("NFSMW_SKIPFE_HEAT", "3");
    {
        const Launch l = FromEnvironment();
        CHECK(l.copsEnabled, "NFSMW_SKIPFE_COPS=1 enables");
        CHECK(l.heatLevel == 3, "heat %d", l.heatLevel);
    }
    SetEnv("NFSMW_SKIPFE_HEAT", "7");
    CHECK(FromEnvironment().heatLevel == 7, "heat 7 (the Black Edition challenge's heat)");
    SetEnv("NFSMW_SKIPFE_HEAT", "9");
    CHECK(FromEnvironment().heatLevel == 7, "heat clamped to 7, got %d", FromEnvironment().heatLevel);
    SetEnv("NFSMW_SKIPFE_HEAT", "0");
    CHECK(FromEnvironment().heatLevel == 1, "heat clamped to 1, got %d", FromEnvironment().heatLevel);
    SetEnv("NFSMW_SKIPFE_HEAT", "-2");
    CHECK(FromEnvironment().heatLevel == 1, "negative heat clamped to 1, got %d", FromEnvironment().heatLevel);
    SetEnv("NFSMW_SKIPFE_HEAT", "hot");
    CHECK(FromEnvironment().heatLevel == 1, "bad heat keeps the default, got %d", FromEnvironment().heatLevel);
    SetEnv("NFSMW_SKIPFE_COPS", "0");
    CHECK(!FromEnvironment().copsEnabled, "NFSMW_SKIPFE_COPS=0 is off");
    SetEnv("NFSMW_SKIPFE_COPS", "");
    CHECK(!FromEnvironment().copsEnabled, "empty NFSMW_SKIPFE_COPS is off");
    // Parameters alone don't turn a direct launch on; with it off they don't apply.
    ClearEnv();
    SetEnv("NFSMW_SKIPFE_COPS", "1");
    SetEnv("NFSMW_SKIPFE_HEAT", "5");
    {
        const Launch l = FromEnvironment();
        CHECK(!l.enabled, "cops and heat alone don't enable");
        CHECK(!l.copsEnabled && l.heatLevel == 1, "off keeps the defaults: %d, %d", l.copsEnabled, l.heatLevel);
    }
    ClearEnv();

    // Benchmark mode: off by default; NFSMW_BENCHMARK_MODE turns it on, only with NFSMW_SKIPFE on.
    ClearEnv();
    SetEnv("NFSMW_SKIPFE", "1");
    CHECK(!FromEnvironment().benchmarkMode, "benchmark mode off by default");
    SetEnv("NFSMW_BENCHMARK_MODE", "1");
    CHECK(FromEnvironment().benchmarkMode, "NFSMW_BENCHMARK_MODE=1 enables");
    SetEnv("NFSMW_BENCHMARK_MODE", "0");
    CHECK(!FromEnvironment().benchmarkMode, "NFSMW_BENCHMARK_MODE=0 is off");
    SetEnv("NFSMW_BENCHMARK_MODE", "");
    CHECK(!FromEnvironment().benchmarkMode, "empty NFSMW_BENCHMARK_MODE is off");
    ClearEnv();
    SetEnv("NFSMW_BENCHMARK_MODE", "1");
    {
        const Launch l = FromEnvironment();
        CHECK(!l.enabled, "benchmark mode alone doesn't enable SkipFE");
        CHECK(!l.benchmarkMode, "benchmark mode is off without NFSMW_SKIPFE");
    }
    ClearEnv();

    // bSetRandomSeed's step (bRandom(1) on the seed value), as sub_823AF308 does it.
    CHECK(SeedState(0x12345678u) == 0x807D9BE9u, "SeedState(0x12345678) = 0x%08X", SeedState(0x12345678u));
    CHECK(SeedState(0u) == 0xD8EC395Au, "SeedState(0) = 0x%08X", SeedState(0u));
    CHECK(SeedState(1u) == 0xD0EC395Au, "SeedState(1) = 0x%08X", SeedState(1u));
    CHECK(SeedState(0xFFFFFFFFu) == 0xDF13C6A5u, "SeedState(0xFFFFFFFF) = 0x%08X", SeedState(0xFFFFFFFFu));
    CHECK(SeedState(0x12345678u) != SeedState(0x12345679u), "a different seed is a different state");

    if (g_failures)
    {
        printf("skip_fe_test: %d failure(s)\n", g_failures);
        return 1;
    }
    printf("skip_fe_test: all checks passed\n");
    return 0;
}
