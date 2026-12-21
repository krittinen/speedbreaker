// SpeedBreaker runtime. GPL-3.0-or-later (see COPYING).
//
// Player 1's controller input per simulation frame, recorded to a file and
// played back on a later run, so a race can be driven the same way twice
// (repeatable motion blur comparisons with the direct race launch).
//
//   NFSMW_INPUT_RECORD=<file>  while playing: the pad the game reads through
//       XamInputGetState (user 0) is written whenever it changes, with the
//       world stepper's step count (the 60 Hz simulation step; it restarts at
//       a load) at that read.
//   NFSMW_INPUT_PLAY=<file>    on a later run, at boot: the game gets the
//       recorded pad for the current world step instead of the live one
//       (devices, keyboard, script). Playback wins over recording.
//
// The pad is XInput's as the game receives it: buttons (XInput bits), LT/RT
// (0-255) and the sticks (-32768..32767), after the deadzones, the keyboard
// and NFSMW_INPUT_SCRIPT. While recording or playing, the game's input update
// runs once per world step rather than once a frame (hid/input_step.h), so
// the pad tagged S is the pad step S runs with whatever the frame rate. The
// file is text:
//
//   # SpeedBreaker input recording v1
//   <world step> <buttons, hex> <LT> <RT> <LX> <LY> <RX> <RY>
//
// A line holds from its world step until the next line (or its segment's end,
// after which the pad stays as recorded). A step below the previous line's
// starts a new segment: a new world (the stepper's count went back to 0), and
// playback follows the same restarts. Only player 1 (XInput user 0) is
// recorded; split screen's other players are not.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace hid::inputrecord
{
    struct Pad
    {
        uint16_t buttons = 0;
        uint8_t leftTrigger = 0, rightTrigger = 0;
        int16_t lx = 0, ly = 0, rx = 0, ry = 0;
    };

    bool Same(const Pad& a, const Pad& b);

    // From world step `step` on (until the next change), the pad is `pad`.
    struct Change
    {
        uint32_t step = 0;
        Pad pad;
    };

    // The file's text: the header line, then one line per change.
    std::string Format(const std::vector<Change>& changes);

    // Reads Format's text. On failure `error` says which line and why, and
    // `changes` is left empty.
    bool Parse(std::string_view text, std::vector<Change>& changes, std::string& error);

    // Playback: the recorded pad at a world step. A step below the previous
    // one is a new world, and the next segment of the recording is followed
    // from its first line. Before a segment's first line the pad is neutral
    // (no input); its last line holds until the segment's end.
    class Playback
    {
    public:
        // Segments are found from the changes: a step below the previous
        // change's starts a new one. An empty list leaves it not loaded.
        bool Load(std::vector<Change> changes);
        bool Loaded() const { return !m_segments.empty(); }
        size_t Segments() const { return m_segments.size(); }
        size_t Changes() const { return m_changes.size(); }
        // `step` < 0: no world yet (neutral pad).
        Pad At(int64_t step);
        void Reset();

    private:
        struct Segment
        {
            size_t begin, end;
        };
        std::vector<Change> m_changes;
        std::vector<Segment> m_segments;
        size_t m_segment = 0;
        size_t m_cursor = size_t(-1);  // the last change at or before the step; -1: none yet
        int64_t m_lastStep = -1;
    };

    // The runtime side (hid/input.cpp): the files the environment names,
    // read or opened at the first call, and said so in the log.
    bool Playing();
    bool Recording();

    // A read of player 1's pad (XamInputGetState, user 0) at world step
    // `step` (-1: no world yet): `live` is what the devices and the script
    // give now. Playing: the recorded pad for that step, `live` ignored.
    // Recording: `live`, written to the file when it changed since the last
    // line (or a new world began).
    Pad Read(int64_t step, const Pad& live);

    // Whether Read is driven from a file: playing back or recording (the step-driven
    // input update, hid/input_step.h, runs only then).
    bool Driven();

    // At exit: flushes and closes the recording file.
    void Shutdown();
}
