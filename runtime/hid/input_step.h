// SpeedBreaker runtime. GPL-3.0-or-later (see COPYING).
//
// Step-driven input for hid/input_record.h: while a drive is recorded or played back, the
// game's input update runs once per world step instead of once a frame, so the pad step S gets
// depends only on S, not on how many steps a frame happened to run (a hitch, Frame Rate 30).
#pragma once

#include <cstdint>

namespace hid::inputstep
{
    // The world step the input update running now polls for (hid/input.cpp's WorldStepCount):
    // -1 outside an injected update, when it is the stepper's count itself.
    int64_t PollingStep();
}
