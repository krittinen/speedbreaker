// SpeedBreaker runtime. GPL-3.0-or-later (see COPYING). See input_record.h.
// No stdafx.h: the tests build this file on its own.
#include "input_record.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace hid::inputrecord
{
    bool Same(const Pad& a, const Pad& b)
    {
        return a.buttons == b.buttons && a.leftTrigger == b.leftTrigger && a.rightTrigger == b.rightTrigger &&
            a.lx == b.lx && a.ly == b.ly && a.rx == b.rx && a.ry == b.ry;
    }

    namespace
    {
        void AppendLine(std::string& out, const Change& c)
        {
            char line[96];
            const int n = std::snprintf(line, sizeof(line), "%u %04X %u %u %d %d %d %d\n", c.step, unsigned(c.pad.buttons),
                unsigned(c.pad.leftTrigger), unsigned(c.pad.rightTrigger), int(c.pad.lx), int(c.pad.ly), int(c.pad.rx), int(c.pad.ry));
            if (n > 0)
                out.append(line, size_t(n));
        }

        constexpr std::string_view kHeader = "# SpeedBreaker input recording v1\n";

        // Unsigned digits only, in `base`, no sign; at most `max`.
        bool Digits(std::string_view s, int base, uint64_t& out, uint64_t max)
        {
            if (s.empty())
                return false;
            uint64_t v = 0;
            for (char ch : s)
            {
                unsigned d;
                if (ch >= '0' && ch <= '9')
                    d = unsigned(ch - '0');
                else if (base == 16 && ch >= 'a' && ch <= 'f')
                    d = unsigned(ch - 'a' + 10);
                else if (base == 16 && ch >= 'A' && ch <= 'F')
                    d = unsigned(ch - 'A' + 10);
                else
                    return false;
                v = v * unsigned(base) + d;
                if (v > max)
                    return false;
            }
            out = v;
            return true;
        }

        // A signed decimal integer in [min, max].
        bool Signed(std::string_view s, int64_t min, int64_t max, int64_t& out)
        {
            bool neg = false;
            if (!s.empty() && (s.front() == '-' || s.front() == '+'))
            {
                neg = s.front() == '-';
                s.remove_prefix(1);
            }
            const uint64_t limit = neg ? uint64_t(-(min + 1)) + 1 : uint64_t(max);
            uint64_t v;
            if (!Digits(s, 10, v, limit))
                return false;
            out = neg ? -int64_t(v) : int64_t(v);
            return true;
        }
    }

    std::string Format(const std::vector<Change>& changes)
    {
        std::string out(kHeader);
        for (const Change& c : changes)
            AppendLine(out, c);
        return out;
    }

    bool Parse(std::string_view text, std::vector<Change>& changes, std::string& error)
    {
        changes.clear();
        error.clear();
        size_t lineNo = 0;
        for (std::string_view rest = text; !rest.empty();)
        {
            const size_t nl = rest.find('\n');
            std::string_view line = rest.substr(0, nl);
            rest = nl == std::string_view::npos ? std::string_view() : rest.substr(nl + 1);
            lineNo++;
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
                line.remove_suffix(1);
            while (!line.empty() && (line.front() == ' ' || line.front() == '\t'))
                line.remove_prefix(1);
            if (line.empty() || line.front() == '#')
                continue;

            std::string_view fields[8];
            size_t count = 0;
            for (size_t i = 0; i < line.size();)
            {
                while (i < line.size() && (line[i] == ' ' || line[i] == '\t'))
                    i++;
                if (i >= line.size())
                    break;
                size_t j = i;
                while (j < line.size() && line[j] != ' ' && line[j] != '\t')
                    j++;
                if (count < 8)
                    fields[count] = line.substr(i, j - i);
                count++;
                i = j;
            }
            auto fail = [&](const char* what) {
                error = "line " + std::to_string(lineNo) + ": " + what;
                changes.clear();
                return false;
            };
            if (count != 8)
                return fail("expected 8 fields: step buttons LT RT LX LY RX RY");

            Change c;
            uint64_t u = 0;
            int64_t s = 0;
            if (!Digits(fields[0], 10, u, 0xFFFFFFFFull))
                return fail("bad world step");
            c.step = uint32_t(u);
            if (!Digits(fields[1], 16, u, 0xFFFF))
                return fail("bad buttons");
            c.pad.buttons = uint16_t(u);
            if (!Digits(fields[2], 10, u, 255))
                return fail("bad LT");
            c.pad.leftTrigger = uint8_t(u);
            if (!Digits(fields[3], 10, u, 255))
                return fail("bad RT");
            c.pad.rightTrigger = uint8_t(u);
            int16_t* axes[4] = { &c.pad.lx, &c.pad.ly, &c.pad.rx, &c.pad.ry };
            static const char* const kAxisNames[4] = { "bad LX", "bad LY", "bad RX", "bad RY" };
            for (int a = 0; a < 4; a++)
            {
                if (!Signed(fields[4 + a], -32768, 32767, s))
                    return fail(kAxisNames[a]);
                *axes[a] = int16_t(s);
            }
            changes.push_back(c);
        }
        if (changes.empty())
        {
            error = "no samples";
            return false;
        }
        return true;
    }

    bool Playback::Load(std::vector<Change> changes)
    {
        Reset();
        m_changes = std::move(changes);
        if (m_changes.empty())
            return false;
        size_t begin = 0;
        for (size_t i = 1; i <= m_changes.size(); i++)
            if (i == m_changes.size() || m_changes[i].step < m_changes[i - 1].step)
            {
                m_segments.push_back({ begin, i });
                begin = i;
            }
        return true;
    }

    void Playback::Reset()
    {
        m_changes.clear();
        m_segments.clear();
        m_segment = 0;
        m_cursor = size_t(-1);
        m_lastStep = -1;
    }

    Pad Playback::At(int64_t step)
    {
        if (m_segments.empty() || step < 0)
            return Pad{};
        if (m_lastStep >= 0 && step < m_lastStep)
        {
            // The world restarted (the stepper's count went back): the next segment.
            if (m_segment + 1 < m_segments.size())
                m_segment++;
            m_cursor = size_t(-1);
        }
        m_lastStep = step;
        const Segment& seg = m_segments[m_segment];
        const uint32_t at = uint32_t(step);
        if (m_cursor == size_t(-1))
        {
            if (m_changes[seg.begin].step > at)
                return Pad{};  // before this segment's first line
            m_cursor = seg.begin;
        }
        while (m_cursor + 1 < seg.end && m_changes[m_cursor + 1].step <= at)
            m_cursor++;
        return m_changes[m_cursor].pad;
    }

    namespace
    {
        // One recording's worth of lines before the recorder stops by itself
        // (many hours of driving even with a stick that never rests).
        constexpr uint64_t kMaxChanges = 1'000'000;

        struct State
        {
            bool started = false;
            bool play = false;
            bool record = false;
            bool haveLast = false;
            bool capped = false;
            bool saidFirst = false;
            FILE* file = nullptr;
            std::string path;
            Playback playback;
            uint32_t lastStep = 0;
            Pad lastPad;
            uint64_t lines = 0;
        };
        State s_state;
        std::mutex s_lock;

        std::string ReadAll(FILE* f)
        {
            std::string text;
            char buf[65536];
            size_t n;
            while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0)
                text.append(buf, n);
            return text;
        }

        // The environment, once: NFSMW_INPUT_PLAY (read the file) or else NFSMW_INPUT_RECORD (open one).
        void StartLocked()
        {
            if (s_state.started)
                return;
            s_state.started = true;
            const char* play = std::getenv("NFSMW_INPUT_PLAY");
            const char* record = std::getenv("NFSMW_INPUT_RECORD");
            if (play && *play)
            {
                FILE* f = std::fopen(play, "rb");
                std::string error = "cannot read";
                std::vector<Change> changes;
                bool ok = false;
                if (f)
                {
                    const std::string text = ReadAll(f);
                    std::fclose(f);
                    ok = Parse(text, changes, error) && s_state.playback.Load(std::move(changes));
                }
                if (ok)
                {
                    s_state.play = true;
                    s_state.path = play;
                    fprintf(stderr, "[input] NFSMW_INPUT_PLAY: %zu recorded changes in %zu world(s) from %s; the game gets them, not the live pad\n",
                        s_state.playback.Changes(), s_state.playback.Segments(), play);
                    if (record && *record)
                        fprintf(stderr, "[input] NFSMW_INPUT_RECORD ignored: playback is on\n");
                }
                else
                    fprintf(stderr, "[input] NFSMW_INPUT_PLAY=%s: no playback: %s\n", play, error.c_str());
                return;
            }
            if (record && *record)
            {
                FILE* f = std::fopen(record, "wb");
                if (!f)
                {
                    fprintf(stderr, "[input] NFSMW_INPUT_RECORD=%s: cannot write: %s\n", record, std::strerror(errno));
                    return;
                }
                std::fwrite(kHeader.data(), 1, kHeader.size(), f);
                std::fflush(f);
                s_state.file = f;
                s_state.record = true;
                s_state.path = record;
                fprintf(stderr, "[input] NFSMW_INPUT_RECORD: player 1's pad written to %s, a line per change with its world step\n", record);
            }
        }

        void RecordLocked(int64_t step, const Pad& pad)
        {
            if (!s_state.file || step < 0 || s_state.capped)
                return;
            const uint32_t at = uint32_t(step);
            const bool newWorld = s_state.haveLast && at < s_state.lastStep;
            if (s_state.haveLast && !newWorld && Same(pad, s_state.lastPad))
                return;
            if (s_state.lines >= kMaxChanges)
            {
                s_state.capped = true;
                fprintf(stderr, "[input] NFSMW_INPUT_RECORD: %llu changes in %s, stopping here\n", (unsigned long long)s_state.lines,
                    s_state.path.c_str());
                std::fclose(s_state.file);
                s_state.file = nullptr;
                return;
            }
            std::fprintf(s_state.file, "%u %04X %u %u %d %d %d %d\n", at, unsigned(pad.buttons), unsigned(pad.leftTrigger),
                unsigned(pad.rightTrigger), int(pad.lx), int(pad.ly), int(pad.rx), int(pad.ry));
            std::fflush(s_state.file);
            if (!s_state.saidFirst)
            {
                s_state.saidFirst = true;
                fprintf(stderr, "[input] recording: first line at world step %u\n", at);
            }
            s_state.lastStep = at;
            s_state.lastPad = pad;
            s_state.haveLast = true;
            s_state.lines++;
        }
    }

    bool Playing()
    {
        std::lock_guard lock(s_lock);
        StartLocked();
        return s_state.play;
    }

    bool Recording()
    {
        std::lock_guard lock(s_lock);
        StartLocked();
        return s_state.record;
    }

    Pad Read(int64_t step, const Pad& live)
    {
        std::lock_guard lock(s_lock);
        StartLocked();
        if (s_state.play)
            return s_state.playback.At(step);
        if (s_state.record)
            RecordLocked(step, live);
        return live;
    }

    bool Driven()
    {
        std::lock_guard lock(s_lock);
        StartLocked();
        return s_state.play || s_state.record;
    }

    void Shutdown()
    {
        std::lock_guard lock(s_lock);
        if (s_state.file)
        {
            std::fclose(s_state.file);
            s_state.file = nullptr;
            s_state.record = false;
            fprintf(stderr, "[input] recording to %s: %llu changes\n", s_state.path.c_str(), (unsigned long long)s_state.lines);
        }
    }
}
