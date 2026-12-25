# Play testing: what to send when something goes wrong

Thanks for testing. The game keeps its own logs and can pack everything we
need into one file, so a report takes one button press and a few words
from you.

## Installing

- **Steam Deck, Steam Machine, Steam Frame (SteamOS) and Mac:** the downloads
  on the Releases page, with the setup steps in the [README](../README.md)
  (and the README inside each SteamOS download). The first launch without
  game files offers to install them from your own disc image or extracted
  folder. In Game Mode, set the shortcut's Properties > General > Game
  Resolution to **Native**.
- **From source:** the README's "Building from source", or
  [scripts/steamos/README.md](../scripts/steamos/README.md) for SteamOS.
- **Windows (a beta build for testers):** unzip the kit somewhere (not
  inside the zip) and run `SpeedBreaker.exe`; its `README-TESTER.txt` has
  the rest. It is made with the `windows-clang-tester` CMake preset (no
  console window: everything goes to the session log; labelled "Windows
  beta") and packed with `scripts/windows/make_zip.py`, which checks that no
  game file, user name or user-folder path goes in.

## The menu

- Keyboard: **F1** (on a Mac also **Cmd+,**).
- Controller: **Back + Start** together (on a Steam Deck: the View and Menu
  buttons on either side of the screen).
- The D-pad picks a row, left/right changes it, A selects, LB/RB switch
  pages, B closes. The game pauses while the menu is open.
- The **Controls** page: choose a row, Left or Right for its first or second key, press A (or
  Enter), then the key you want; Esc or B cancels. Y (Backspace) clears a key, X (Delete) restores
  the row, *Reset page* the whole table.

## When something goes wrong

1. Open the menu, go to the **Advanced** page (LB/RB, or Q/E) and choose
   **Save Bug Report** (A, or Enter).
2. A notice at the bottom of the screen says where the file went:
   `speedbreaker-bug-report-v<version>-<date>_<time>.zip` (a Windows beta adds
   its label: `...-windows-beta-<build date>-<commit>.zip`) on your
   **Desktop** (on SteamOS, `/home/deck/Desktop`: switch to Desktop Mode to
   pick it up; on iPhone and iPad, the Files app's SpeedBreaker folder; on
   Windows, the Desktop Explorer shows, OneDrive's if it backs that up), or,
   if there is no Desktop (or it can't take the file), in the game's data
   folder (below).
3. Send that .zip with a few words: what you were doing, what you expected,
   what happened, and roughly how long into the session (the logs count
   seconds from launch).

With **Smooth Motion** on (Settings > Display, on a Mac's 120 Hz screen, or a 120 or 90 Hz one on
SteamOS or Linux), say so, and for a picture
problem whether it showed in a race, a cutscene or a menu: the log records each step between full
in-between pictures, lighter ones and 60 ("[hfr]" lines), and when.

If the game **crashed**, just launch it again: it says it saved a crash
report, and the next Save Bug Report includes it.

If the game **froze** (no picture change for 20 seconds, outside loading),
it writes a hang report by itself and says so. Open the menu and save a bug
report right there if you can; if you can't, quit (Steam's Exit Game, or
close the window), launch again and save one then: the hang report is kept.

A bug report holds the last five sessions' logs, any crash and hang
reports, your settings.toml, a summary of the machine (OS, CPU, memory, GPU
and driver, display, the settings in effect) and a screenshot of the last
game frame without the menu over it. Paths in your home folder show as `~`
(on Windows, your user folder shows as `%USERPROFILE%`). Nothing is sent
anywhere by the game: you send the file.

## Where the logs live

Each launch writes its own log (the newest five are kept), named after the
date and time it started, next to any `crash-*.txt` and `hang-*.txt`
reports:

- Linux / SteamOS: `~/.local/share/speedbreaker/logs/`
  (`$XDG_DATA_HOME/speedbreaker/logs/` if that is set; in portable mode,
  `data/logs/` in the game's folder, next to `portable.txt`)
- macOS: `~/Library/Application Support/SpeedBreaker/logs/`
- Windows: `%LOCALAPPDATA%\SpeedBreaker\logs\` (paste it into Explorer's
  address bar; in portable mode, `data\logs\` next to `SpeedBreaker.exe`
  and `portable.txt`). Keep `SpeedBreaker.pdb` next to `SpeedBreaker.exe`:
  crash and hang reports take the names of the game's functions from it.

On SteamOS the launcher also leaves the latest session's output in
`last-run.log`, in the game's folder (`~/Games/SpeedBreaker/` for the
download).

The first lines of every log say which build it is
(`[build] SpeedBreaker v<version> (<commit>), built ...`, or for a Windows
beta `[build] SpeedBreaker v<version> Windows beta <date> (<commit>): built
...`, also shown at the bottom of Settings > Advanced), whether this version
is new since the last run (`[version] updated from v<a> to v<b>`, or `first
run`), and describe the machine (`[system] ...`).

## Booting straight into a race (developers)

For repeatable comparisons (motion blur A/B tests and the like), a run can skip the frontend and
boot into a race through the game's own developer **SkipFE** path. It is off unless the environment
variable `NFSMW_SKIPFE=1` is set; the log then starts with a `[skipfe] direct race launch on: ...`
line naming the values written before the game's first frame.

- `NFSMW_SKIPFE_RACE`: the race to run, by its id from the game's race list (an event id such as
  `16.2.1` or `3.1.1`, at most 15 characters). Without it no race is built: the game loads the
  city in free roam instead.
- `NFSMW_SKIPFE_TRACK`: the game's track number (default `2000`, the disc's own value)
- `NFSMW_SKIPFE_LAPS`: laps in the race (default `2`)
- `NFSMW_SKIPFE_AI`: AI opponents (default `0`)
- `NFSMW_SKIPFE_TRAFFIC`: the race's traffic, in percent `0`-`100` (clamped; default `0`, no
  traffic). The game's own quick-race presets use 10 (light), 30 (medium) and 50 (heavy).
- `NFSMW_SKIPFE_DIFFICULTY`: the opponent AI level: `0` easy, `1` medium, `2` hard (clamped;
  default `0`). The game's race builder turns it into its `DifficultyLevel` attribute: 33, 66, 100.
- `NFSMW_SKIPFE_COPS=1`: the race has cops. The game's own SkipFE race builder always turns cops
  off; with this the runtime does to the SkipFE race what the normal Quick Race path does for a
  race with cops on (`CopsInRace`, the race's heat level and `ForceHeatLevel`) and re-enables the
  cop manager. The log gets `[skipfe] cops on, heat N: ...`.
- `NFSMW_SKIPFE_HEAT`: the base heat level with cops, `1`-`7` (clamped; default `1`). `7` is the
  heat of the Black Edition challenge (event `19.9.70`), whose police are supercharged Rhino SUVs.
  The pursuit's base heat is set to it and its ceiling raised to at least it (heat 1-5 keeps the
  normal 5 ceiling), so heat 7 stays 7 instead of dropping to 5.
- `NFSMW_SKIPFE_CAR`: a car key from the game's car list, e.g. `bmwm3gtre46` (default the disc's own)
- `NFSMW_SKIPFE_SEED`: what the game's random-number generator is seeded with instead of the clock
  (decimal, or `0x` hex; default `0x12345678`), so that opponent cars and AI choices are the same
  on every run. Change it to get a different (still repeatable) set of opponents.
- `NFSMW_SKIPFE_PLAYER_AI=1`: the player's car is driven by the game's own AI driver instead of
  the pad (the game's `AIVehicleHuman` AI-control switch), so with `NFSMW_SKIPFE_AI=3` the race
  is four AI cars; nothing reads the controller. The switch is flipped once the race world has
  run `NFSMW_SKIPFE_PLAYER_AI_STEP` steps (default `630`, about 10 s in, just after the staged
  start). The log gets `[skipfe] player car handed to the game's AI driver at world step N`.
- `NFSMW_BENCHMARK_MODE=1`: quits the game 5 seconds after the player's racer finishes the race
  (for unattended benchmark runs: run with `NFSMW_SKIPFE=1 ... NFSMW_BENCHMARK_MODE=1`, the
  process exits with code 0 through the normal window-close path; the 5 s delay leaves the race
  over screen up first). It only applies while SkipFE is on (`NFSMW_SKIPFE` set); the log gets
  `[skipfe] NFSMW_BENCHMARK_MODE: the player finished the race, quitting in 5 s`, then
  `[skipfe] NFSMW_BENCHMARK_MODE: 5 s after the finish, quitting` and the normal `window closed`
  shutdown lines. Hook: `GRacerInfo::FinishRace` (`sub_82335150`), which the race's
  `NotifyRaceFinished` and the internal finish path both call; only the player's `GRacerInfo`
  (`GRaceStatus::fObj + 0x20`) triggers it, not AI racers.

The race ids and their track names are listed in [TRACK_IDS.md](TRACK_IDS.md): `NFSMW_SKIPFE_RACE`
is a race event id such as `3.1.1` (Omega & Industries) or `14.2.3` (Rockridge & Union), and
`NFSMW_SKIPFE_TRACK` is a TrackInfo number — `2000` (Most Wanted World) is the only map whose
region data is on the disc. Each event's track map image (the city with the route in white) is
in `docs/track_maps/<event id>.png`, extracted as described in [TRACK_IDS.md](TRACK_IDS.md).

Unset variables keep the disc's default; a value that isn't an integer is ignored. On Windows, in
`cmd`:

```bat
set NFSMW_SKIPFE=1
set NFSMW_SKIPFE_RACE=3.1.1
set NFSMW_SKIPFE_LAPS=2
set NFSMW_SKIPFE_AI=3
set NFSMW_SKIPFE_CAR=bmwm3gtre46
set NFSMW_SKIPFE_SEED=0x12345678
"C:\Program Files\Need for Speed Most Wanted Speedbreaker\SpeedBreaker.exe"
```

On Linux and SteamOS, prefix the launch: `NFSMW_SKIPFE=1 NFSMW_SKIPFE_RACE=3.1.1 %command%` (Steam
shortcut launch options).

### Recording and replaying a drive (developers)

Player 1's controller input can be recorded to a file and played back on a later run, so a race
is driven the same way every time (with `NFSMW_SKIPFE_SEED`, even the AI gets the same input on the
same simulation step).

- `NFSMW_INPUT_RECORD=<file>`: while you drive, the pad the game reads (buttons, triggers, sticks,
  after the deadzones, the keyboard and `NFSMW_INPUT_SCRIPT`) is written to `<file>` whenever it
  changes, each line tagged with the world's simulation step count (the 60 Hz step; a load starts it
  over). The log says `[input] NFSMW_INPUT_RECORD: ...` and at exit `[input] recording to ...: N
  changes`.
- `NFSMW_INPUT_PLAY=<file>`: on a later run, the game gets the recorded pad for the current
  simulation step instead of the live pad (keyboard, gamepad and `NFSMW_INPUT_SCRIPT` are ignored
  while it plays). The log says `[input] NFSMW_INPUT_PLAY: N recorded changes in M world(s) ...`.
  Playback wins if both variables are set.

While recording or playing back, the game's input update runs once per simulation step instead of
once a frame (`hid/input_step.h`). The 360 polls the pad in its input update at the start of a
frame (`sub_823A2F90`), before the world stepper runs the frame's steps: a frame that runs two or
more steps (a hitch, or Frame Rate 30, which normally runs two steps a frame) runs them all on the
one sample. The runtime runs that input update again after every step that another step follows in
the same frame, polling for the next step, so the pad tagged with step S is the pad step S runs
with, whatever the frame rate or a hitch: recording and playback do not desync when frame pacing
changes, and the game keeps its normal pacing (no steps are dropped).

The file is text, one line per change, a line holding until the next one:

```text
# SpeedBreaker input recording v1
<world step> <buttons, hex> <LT> <RT> <LX> <LY> <RX> <RY>
```

The step being below the previous line's is a new world (the stepper restarted), and playback
follows the same restarts; before a segment's first line the pad is neutral. Only player 1 (XInput
user 0) is recorded. To record, set `NFSMW_INPUT_RECORD` with the `NFSMW_SKIPFE_*` variables, start
the race, drive it through, and quit; to replay, set `NFSMW_INPUT_PLAY` to that file with the same
`NFSMW_SKIPFE_*` (and `NFSMW_SKIPFE_SEED`) values instead.

`NFSMW_INPUT_TRACE=1` (a diagnostic, for a replay that still does not match its recording) writes
to the log: `[input] itrace f|i|s` with the frame, world step and the game's random-number states
(bRandom, SimRandom) at the start of each frame's input update (`f`), inside an injected step
update (`i`) and after each step's tasks (`s`); and `[input] ipoll` with the pad each poll
returned and the step it was for. Comparing a recording's log with its playback's shows whether
the pads matched, whether the per-step updates ran, and the first step at which the random
streams part (within the step, or between steps in the frame's other services). Each `f` and `s`
line is followed by an `[input] itrace v` line with every listed vehicle's world id, position and
third axis row (raw hex floats, from its body matrix), so the two runs can be compared to the
step the simulation itself parts.

## JFA object motion blur and the A/B switch (developers)

This branch carries the JFA (jump-flood) object motion blur: the per-object blur reads a
640x360 dilation map of the picture's object velocities (a compute pass before the combine draw;
trail reach 1.0 picture intervals, sideways cone 0.3, capped at 40 picture pixels, 5 flood
passes). A non-object pixel a covering object's trail reaches takes the object's colour along its
motion, and object pixels blend the static background behind them over their own gather (faked
transparency, 0.5).

`NFSMW_MV_JFA=0` disables it for A/B runs: the per-object blur then draws the shader variant it
had before the JFA work (the same SPIR-V and pipeline, binding 31 only) and no dilation pass is
recorded, so a timed run with the variable set costs the same as a pre-JFA build. The log prints
one line at the first combine draw: `[jfa] object motion blur: on` (default) or `... off
(NFSMW_MV_JFA=0 disables the JFA dilation for A/B runs)`. With the boot-to-race variables a
fixed, repeatable run is e.g. (cmd):

```bat
set NFSMW_SKIPFE=1
set NFSMW_SKIPFE_RACE=3.1.1
set NFSMW_SKIPFE_TRACK=2000
set NFSMW_SKIPFE_LAPS=2
set NFSMW_BENCHMARK_MODE=1
set NFSMW_MV_JFA=0
```

### Measuring the GPU cost of the motion blur (developers)

`NFSMW_MV_GPU_TIME=1` prints a `[mvtime]` line every 120 frames with the GPU time, per frame, of
the motion blur's own work on the picture just rendered:

- **blur shader (race combine)** — the render pass that draws the race picture's combine
  (`ps_d52a5eb6`, patched by the Motion Blur setting: the game's blur in Original, no blur in
  Off, the per-object blur in Per-object): its time is the motion blur shader's cost;
- **shot combine** — the same for a cutscene camera shot's composite;
- **world passes** — the render passes drawing the world (the scene depth target): in Per-object
  mode the vehicles' and props' draws there also write the object velocity target and run the
  velocity shader variants, so this number against the Motion Blur settings is the motion
  vectors' GPU cost;
- **JFA dilation** — the compute dispatches of the jump-flood dilation (Per-object with JFA on);
- **velocity clear** — clearing the object velocity target once per picture (Per-object);
- **GPU executing** — the whole frame's GPU execution time from the renderer's timestamps.

Each line names the Motion Blur setting in force (with the shutter and whether JFA is on). The
timestamps are read a picture or two later without waiting for the GPU (nothing is flushed), so
the measurement leaves frame pacing as it is. Compare the four configurations on the same drive
(`NFSMW_SKIPFE` + `NFSMW_INPUT_PLAY`, or `NFSMW_BENCHMARK_MODE=1`), one run each:

| configuration | Motion Blur setting | extra |
|---|---|---|
| Original Motion Blur | Original | |
| Motion Blur off | Off | |
| Per-Object (No JFA) | Per-object | `NFSMW_MV_JFA=0` |
| Per-Object (JFA) | Per-object | (default) |

Then: the blur shader's cost = blur shader (race combine) minus the Off value; the motion vectors'
cost = world passes (Per-object) minus world passes (Off), the same passes' time; the JFA's cost =
JFA dilation + (blur shader with JFA minus blur shader with `NFSMW_MV_JFA=0`). `[mvtime]`'s `GPU
executing` and the `[perf]` line's `executing` give the whole-frame figure for the same windows.
