// Tests for the player 1 input recorder and playback (hid/input_record.h,
// hid/input_record.cpp): the file format, playback by world step with the
// stepper's restarts, and the NFSMW_INPUT_RECORD / NFSMW_INPUT_PLAY wiring.
// The environment is read once per process, so playback runs in a child of
// this test ("--play <file>"). From the repo root:
//   clang++ -std=c++20 -O2 -Iruntime tests/input_record_test.cpp runtime/hid/input_record.cpp -o build/input_record_test
#include <hid/input_record.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#ifndef _WIN32
#include <sys/wait.h>
#endif

static int g_failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { g_failures++; printf("  FAIL %s:%d: %s: ", __FILE__, __LINE__, #cond); printf(__VA_ARGS__); printf("\n"); } } while (0)

namespace
{
    using namespace hid::inputrecord;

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

    bool SameChange(const Change& a, const Change& b)
    {
        return a.step == b.step && Same(a.pad, b.pad);
    }

    bool SameChanges(const std::vector<Change>& a, const std::vector<Change>& b)
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); i++)
            if (!SameChange(a[i], b[i]))
                return false;
        return true;
    }

    Pad MakePad(uint16_t buttons, uint8_t lt, uint8_t rt, int16_t lx, int16_t ly, int16_t rx, int16_t ry)
    {
        Pad p;
        p.buttons = buttons;
        p.leftTrigger = lt;
        p.rightTrigger = rt;
        p.lx = lx;
        p.ly = ly;
        p.rx = rx;
        p.ry = ry;
        return p;
    }

    std::string ReadFile(const std::string& path)
    {
        std::ifstream f(path, std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        return ss.str();
    }

    bool Exists(const std::string& path)
    {
        std::ifstream f(path, std::ios::binary);
        return f.good();
    }

    // The recording file's text the recorder should have written for `changes`.
    void TestFormatAndParse()
    {
        const Pad idle = MakePad(0, 0, 0, 0, 0, 0, 0);
        const Pad accel = MakePad(0x1000, 0, 200, 0, 32767, -1, 1);
        const Pad full = MakePad(0xF3FF, 255, 255, -32768, 32767, -32768, 32767);
        CHECK(Same(idle, Pad{}), "a default pad is neutral");
        CHECK(Same(accel, accel) && !Same(accel, full), "Same compares every field");
        CHECK(!Same(MakePad(0x0001, 0, 0, 0, 0, 0, 0), idle), "buttons differ");
        CHECK(!Same(MakePad(0, 1, 0, 0, 0, 0, 0), idle), "LT differs");
        CHECK(!Same(MakePad(0, 0, 1, 0, 0, 0, 0), idle), "RT differs");
        CHECK(!Same(MakePad(0, 0, 0, 1, 0, 0, 0), idle), "LX differs");
        CHECK(!Same(MakePad(0, 0, 0, 0, 1, 0, 0), idle), "LY differs");
        CHECK(!Same(MakePad(0, 0, 0, 0, 0, 1, 0), idle), "RX differs");
        CHECK(!Same(MakePad(0, 0, 0, 0, 0, 0, 1), idle), "RY differs");

        const std::vector<Change> changes = { { 0, idle }, { 10, accel }, { 25, full }, { 3, accel } };
        const std::string text = Format(changes);
        CHECK(text == "# SpeedBreaker input recording v1\n"
                "0 0000 0 0 0 0 0 0\n"
                "10 1000 0 200 0 32767 -1 1\n"
                "25 F3FF 255 255 -32768 32767 -32768 32767\n"
                "3 1000 0 200 0 32767 -1 1\n",
            "Format writes the header and one line per change:\n%s", text.c_str());

        std::vector<Change> parsed;
        std::string error = "stale";
        CHECK(Parse(text, parsed, error), "Format's text parses: %s", error.c_str());
        CHECK(SameChanges(parsed, changes), "round trip keeps every change");

        // Comments, blank lines, CRLF, padding, lowercase hex and a + sign.
        const std::string loose = "# comment\r\n\r\n  0 0000 0 0 0 0 0 0  \r\n10 abcd\t1\t2\t+3\t-4\t 5 6\n#tail\n";
        CHECK(Parse(loose, parsed, error), "loose text parses: %s", error.c_str());
        const std::vector<Change> looseExpected = { { 0, idle }, { 10, MakePad(0xABCD, 1, 2, 3, -4, 5, 6) } };
        CHECK(SameChanges(parsed, looseExpected), "loose text's values");
        CHECK(Parse("7 FFFF 255 255 -32768 32767 -32768 32767", parsed, error), "last line need not end in a newline: %s",
            error.c_str());
        CHECK(parsed.size() == 1 && parsed[0].step == 7 && Same(parsed[0].pad, MakePad(0xFFFF, 255, 255, -32768, 32767, -32768, 32767)),
            "no trailing newline");

        auto bad = [&](const char* body, int lineNo, const char* what) {
            std::vector<Change> out = { { 9, idle } };
            std::string err;
            const std::string doc = std::string("# SpeedBreaker input recording v1\n") + body;
            const bool ok = Parse(doc, out, err);
            CHECK(!ok, "%s must not parse", body);
            const std::string expected = "line " + std::to_string(lineNo) + ": ";
            CHECK(err.rfind(expected, 0) == 0, "%s: error '%s' names line %d", body, err.c_str(), lineNo);
            CHECK(err.find(what) != std::string::npos, "%s: error '%s' says %s", body, err.c_str(), what);
            CHECK(out.empty(), "%s: a failed parse leaves no changes", body);
        };
        bad("0 0000 0 0 0 0 0\n", 2, "8 fields");
        bad("0 0000 0 0 0 0 0 0 0\n", 2, "8 fields");
        bad("5 0000 0 0 0 0 0 -32769\n", 2, "bad RY");
        bad("5 0000 0 0 0 0 0 32768\n", 2, "bad RY");
        bad("5 0000 0 0 -32769 0 0 0\n", 2, "bad LX");
        bad("5 0000 0 0 1.5 0 0 0\n", 2, "bad LX");
        bad("5 0000 0 0 0 0 0 0x10\n", 2, "bad RY");
        bad("-1 0000 0 0 0 0 0 0\n", 2, "bad world step");
        bad("4294967296 0000 0 0 0 0 0 0\n", 2, "bad world step");
        bad("abc 0000 0 0 0 0 0 0\n", 2, "bad world step");
        bad("5 10000 0 0 0 0 0 0\n", 2, "bad buttons");
        bad("5 -1 0 0 0 0 0 0\n", 2, "bad buttons");
        bad("5 0000 256 0 0 0 0 0\n", 2, "bad LT");
        bad("5 0000 -1 0 0 0 0 0\n", 2, "bad LT");
        bad("5 0000 0 256 0 0 0 0\n", 2, "bad RT");
        bad("5 0000 0 0 0 0 0 0\n6 0000 0 0 0 0 0 0\nx 0000 0 0 0 0 0 0\n", 4, "bad world step");
        {
            std::vector<Change> out = { { 9, idle } };
            std::string err;
            CHECK(!Parse("# SpeedBreaker input recording v1\n\n# nothing here\n", out, err), "no lines does not parse");
            CHECK(err == "no samples", "empty text's error is 'no samples': %s", err.c_str());
            CHECK(out.empty(), "empty text leaves no changes");
            CHECK(!Parse("", out, err) && err == "no samples", "empty document does not parse");
        }
    }

    void TestPlayback()
    {
        const Pad idle = Pad{};
        const Pad a = MakePad(0x1000, 0, 0, 0, 0, 0, 0);
        const Pad b = MakePad(0x2000, 0, 0, 0, 0, 0, 0);
        const Pad c = MakePad(0x4000, 0, 0, 0, 0, 0, 0);
        const Pad d = MakePad(0x8000, 0, 0, 0, 0, 0, 0);

        Playback pb;
        CHECK(!pb.Loaded() && pb.At(0).buttons == 0, "not loaded: neutral");
        CHECK(!pb.Load(std::vector<Change>{}), "an empty recording does not load");
        CHECK(!pb.Loaded(), "still not loaded");

        // One segment: nothing before the first line, each line holds until the next, the last holds to the end.
        CHECK(pb.Load({ { 5, a }, { 8, b }, { 20, c } }), "loads");
        CHECK(pb.Loaded() && pb.Segments() == 1 && pb.Changes() == 3, "one segment of three changes");
        CHECK(Same(pb.At(-1), idle), "no world yet: neutral");
        CHECK(Same(pb.At(0), idle), "before the first line: neutral");
        CHECK(Same(pb.At(4), idle), "still before the first line");
        CHECK(Same(pb.At(5), a), "at the first line");
        CHECK(Same(pb.At(5), a), "read again at the same step: the same pad");
        CHECK(Same(pb.At(7), a), "holds");
        CHECK(Same(pb.At(8), b), "at the second line");
        CHECK(Same(pb.At(19), b), "holds");
        CHECK(Same(pb.At(20), c), "at the third line");
        CHECK(Same(pb.At(100000), c), "the last line holds to the end of the world");
        CHECK(Same(pb.At(-1), idle), "a read with no world in between is neutral");
        CHECK(Same(pb.At(100000), c), "and does not restart the world");

        // Two segments: the step going back is a new world, followed from its own first line.
        CHECK(pb.Load({ { 5, a }, { 8, b }, { 2, c }, { 4, d } }), "loads two segments");
        CHECK(pb.Segments() == 2 && pb.Changes() == 4, "two segments of two changes");
        CHECK(Same(pb.At(5), a), "first world, first line");
        CHECK(Same(pb.At(8), b), "first world, second line");
        CHECK(Same(pb.At(300), b), "first world's last line holds");
        CHECK(Same(pb.At(0), idle), "second world before its first line (step 2): neutral");
        CHECK(Same(pb.At(1), idle), "still before its first line");
        CHECK(Same(pb.At(2), c), "second world, first line");
        CHECK(Same(pb.At(4), d), "second world, second line");
        CHECK(Same(pb.At(5000), d), "second world's last line holds");
        // A third world than the recording has: the last segment plays again from its start.
        CHECK(Same(pb.At(0), idle), "a world after the recording's last: neutral before its first line");
        CHECK(Same(pb.At(4), d), "and its lines again");

        // Load starts over; Reset forgets everything.
        CHECK(pb.Load({ { 1, a } }), "reloads");
        CHECK(Same(pb.At(1), a), "after reload the first line");
        pb.Reset();
        CHECK(!pb.Loaded() && pb.At(1).buttons == 0, "after Reset: neutral");

        // A recording whose first line is at step 0: the neutral pad from the start, then the changes.
        CHECK(pb.Load({ { 0, idle }, { 1, a } }), "loads with a step 0 line");
        CHECK(Same(pb.At(0), idle), "step 0 line");
        CHECK(Same(pb.At(1), a), "step 1 line");

        // Two lines at one step (the pad changed between two polls of the same step): the later one holds.
        CHECK(pb.Load({ { 5, a }, { 5, b }, { 8, c } }), "loads two lines at one step");
        CHECK(Same(pb.At(5), b), "two lines at step 5: the second one");
        CHECK(Same(pb.At(6), b), "and it holds");
        CHECK(Same(pb.At(8), c), "step 8");
    }

    void TestRecordingEnvironment(const std::string& path)
    {
        SetEnv("NFSMW_INPUT_PLAY", nullptr);
        SetEnv("NFSMW_INPUT_RECORD", path.c_str());
        CHECK(!Playing(), "recording: not playing");
        CHECK(Recording(), "recording: recording");
        CHECK(Driven(), "recording: the step-driven input runs");

        const Pad idle = Pad{};
        const Pad a = MakePad(0x1000, 0, 200, 0, 32767, 1, -1);
        const Pad b = MakePad(0x2000, 5, 0, -32768, 0, 0, 0);

        CHECK(Same(Read(-1, a), a), "before a world: the live pad comes back");
        CHECK(Same(Read(3, idle), idle), "step 3: the live pad comes back");
        CHECK(Same(Read(3, idle), idle), "step 3 again");
        CHECK(Same(Read(4, a), a), "step 4: the pad changed");
        CHECK(Same(Read(5, a), a), "step 5: unchanged");
        CHECK(Same(Read(6, idle), idle), "step 6: released");
        CHECK(Same(Read(1, b), b), "step 1: the world restarted");
        CHECK(Same(Read(2, b), b), "step 2: unchanged");
        CHECK(Same(Read(0, idle), idle), "step 0: another world");
        Shutdown();
        CHECK(!Recording(), "after Shutdown: not recording");
        CHECK(!Driven(), "after Shutdown: not driven");

        const std::string text = ReadFile(path);
        const std::vector<Change> expected = { { 3, idle }, { 4, a }, { 6, idle }, { 1, b }, { 0, idle } };
        CHECK(text == Format(expected), "the recorded file:\n%s\nexpected:\n%s", text.c_str(), Format(expected).c_str());
        std::remove(path.c_str());
    }

    // The pads of the file the playback child reads (written by the parent).
    Pad PlayedA() { return MakePad(0xFFF7, 10, 20, -100, 100, 0, 0); }
    Pad PlayedB() { return MakePad(0x0001, 0, 0, 5, 6, 7, 8); }

    void TestPlaybackEnvironment(const std::string& path, const std::string& recordPath)
    {
        SetEnv("NFSMW_INPUT_PLAY", path.c_str());
        SetEnv("NFSMW_INPUT_RECORD", recordPath.c_str());
        CHECK(Playing(), "playback: playing");
        CHECK(!Recording(), "playback: recording is off");
        CHECK(Driven(), "playback: the step-driven input runs");
        std::remove(recordPath.c_str());

        const Pad a = PlayedA();
        const Pad b = PlayedB();
        const Pad live = MakePad(0xFFFF, 255, 255, 1234, 4321, 111, 222);
        CHECK(Same(Read(0, live), Pad{}), "before the first line: neutral, not the live pad");
        CHECK(Same(Read(2, live), a), "step 2: the recorded pad, not the live pad");
        CHECK(Same(Read(5, live), b), "step 5: the recorded pad");
        CHECK(Same(Read(9, live), b), "step 9: holds");
        CHECK(Same(Read(1, live), b), "new world: the second segment starts at step 1");
        CHECK(Same(Read(0, live), Pad{}), "the second segment's step 0 line is neutral");

        CHECK(!Exists(recordPath), "NFSMW_INPUT_RECORD is ignored while playing");
    }
}

int main(int argc, char** argv)
{
    if (argc >= 4 && std::string(argv[1]) == "--play")
    {
        TestPlaybackEnvironment(argv[2], argv[3]);
        if (g_failures)
        {
            printf("input_record_test (playback child): %d FAILED\n", g_failures);
            return 1;
        }
        printf("input_record_test (playback child): all passed\n");
        return 0;
    }

    TestFormatAndParse();
    TestPlayback();
    TestRecordingEnvironment("input_record_test_record.txt");

    // Playback of a recording written from Format's text, in a child process (the environment is read once).
    const std::string playPath = "input_record_test_play.txt";
    const Pad a = PlayedA();
    const Pad b = PlayedB();
    const std::vector<Change> recorded = { { 1, a }, { 3, b }, { 560, b }, { 0, Pad{} }, { 1, b }, { 2, b } };
    {
        std::ofstream f(playPath, std::ios::binary);
        f << Format(recorded);
    }
    const std::string recordPath = "input_record_test_child_record.txt";
    if (std::remove(recordPath.c_str()) != 0)
    { /* not there: fine */ }
    std::string childCommand = "\"" + std::string(argv[0]) + "\" --play \"" + playPath + "\" \"" + recordPath + "\"";
#ifdef _WIN32
    childCommand = "\"" + childCommand + "\"";  // cmd.exe's /c strips the outer quotes otherwise
#endif
    const int child = std::system(childCommand.c_str());
#ifdef _WIN32
    CHECK(child == 0, "the playback child passed (exit %d)", child);
#else
    CHECK(WIFEXITED(child) && WEXITSTATUS(child) == 0, "the playback child passed (status %d)", child);
#endif
    std::remove(playPath.c_str());
    std::remove(recordPath.c_str());

    if (g_failures)
    {
        printf("input_record_test: %d FAILED\n", g_failures);
        return 1;
    }
    printf("input_record_test: all passed\n");
    return 0;
}
