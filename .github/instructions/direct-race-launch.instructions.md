---
description: "SpeedBreaker testing memory: booting the game directly into a parameterised race (the built-in SkipFE path) and RNG determinism, from the GameCube reference decompilation"
applyTo: "runtime/game/**,docs/TESTING.md"
---

# Direct race launch (skip the frontend) — shared memory

Gathered 2026-12-17 from the GameCube reference decompilation (`nfsmw-reference/src/Speed/Indep/...`,
copied in the session files folder `nfsmw-reference/`); the paths below are relative to
`Speed/Indep/Src/`. These are the GameCube symbols; the Xbox 360 addresses would come from the
Ghidra project, not this reference.

## Where this work lives (2026-12-21 branch cleanup)

- The boot-to-race experiments (SkipFE direct race launch, fixed `bRandom` seed, input record/playback,
  per-step input update, `NFSMW_INPUT_TRACE`, `NFSMW_SKIPFE_PLAYER_AI`) are on their own branch
  **`boot-to-race`** (worktree `D:\Rafael\Repositories\speedbreaker-boot-to-race`, tip
  `6dd5691`, one commit on `upstream/main` `35aba39` v0.2.8; only the boot-to-race code, tests and
  docs, no motion blur). It builds and `skip_fe_test` / `input_record_test` pass.
- Installed build (2026-12-21 16:53): **`SpeedBreaker-boot.exe`** in the game folder (boot-to-race
  code commit `3c3216a`, exe SHA-256 50225af2…), beside `SpeedBreaker.exe` (motion-blur-pr) and
  `SpeedBreaker-debug.exe` (motion-blur-experiments). Boot-to-race batch files there (all: race
  3.1.1, track 2000, 2 laps, car bmwm3gtre46, seed 0x12345678): `run_ai4_no_input.bat` (4 AI cars,
  no player input: `NFSMW_SKIPFE_AI=3` + `NFSMW_SKIPFE_PLAYER_AI=1`), `record_input_solo.bat`
  (1 player, no AI: `NFSMW_SKIPFE_AI=0` + `NFSMW_INPUT_RECORD` -> `race_input_solo.txt`) and
  `play_input_solo.bat` (`NFSMW_SKIPFE_AI=0` + `NFSMW_INPUT_PLAY` <- `race_input_solo.txt`).
- `motion-blur-experiments` (experiments, F9 view, debugging, docs) and `motion-blur-pr` (clean PR)
  do not carry any boot-to-race code. `mvd-diag` (worktree `speedbreaker-motion-blur-pr`) is the
  old all-in-one archive: the motion blur code there is behind the PR, so build boot-to-race from
  the `boot-to-race` branch.
- The notes below are the history of the experiments (addresses, findings, builds); the branch and
  build names they cite are the `mvd-diag` builds of 2026-12-18..21 (see motion-blur.instructions.md
  for the installed exes).

## The built-in path: `SkipFE` ("skip frontend")

The game can boot straight into a fully parameterised race, skipping the frontend:

- `Main.cpp:563`: `if (SkipFE) RaceStarter::StartSkipFERace(); else TheGameFlowManager.LoadFrontend();`
- `RaceStarter::StartSkipFERace()` (`Frontend/RaceStarter.cpp:96`) fills `TheRaceParameters` from
  the `SkipFE*` globals (track number, players, direction, traffic oncoming, race type,
  point-to-point, laps, AI cars, max cops, damage, difficulty, player starts behind the AI,
  controller config per player, camera POV), then `TheGameFlowManager.UnloadFrontend()` if in the
  frontend, else `LoadTrack()`.
- The parameter globals: declared `Misc/Config.h:18-53`, defaults `Misc/Config.cpp:10-44`:

| variable | default | meaning |
|---|---|---|
| `SkipFE` | 0 | the switch |
| `SkipFETrackNumber` | 2000 | track to load |
| `SkipFERaceID[16]` | "" | optional race name, resolved in `GRaceDatabase` |
| `SkipFEPlayerCar` | "bwm3gtre46" | car key (also used by the HUD, `FEPkg_Hud.cpp:225`) |
| `SkipFENumPlayerCars` / `SkipFESplitScreen` | 1 / 0 | players |
| `SkipFENumAICars` | 0 | opponents |
| `SkipFENumLaps` | 2 | laps |
| `SkipFEMaxCops` / `SkipFEHelicopter` / `SkipFEDisableCops` | 0 / 0 / 1 | pursuit (read in `AICopManager.cpp:311`) |
| `SkipFETrafficDensity` / `SkipFEDisableTraffic` / `SkipFETrafficOncoming` | 0 / 0 / 0.5 | traffic (`AITrafficManager.cpp:212,632`) |
| `SkipFEPovType1`, `SkipFEControllerConfig1/2` | 2, -1, -1 | camera, controls |
| `SkipFEDamageEnabled`, `SkipFEDifficulty`, `SkipFETrackDirection`, `SkipFEPoint2Point`, `SkipFERaceType` | 1, ..., forward, 0 | race rules |
| `SkipFEOverrideStartPosition` | null | start position (`World.cpp:249`) |

- `QuickGame::HandleSkipFEOptions()` (`Sim/Activities/QuickGame.cpp:180`): if `SkipFERaceID` is
  set, looks the race up in `GRaceDatabase`, builds a custom race with reversed/laps/traffic/
  opponents/difficulty/cops, and calls `SetStartupRace(race, kRaceContext_QuickRace)`.
- Flow taken: `BeginWorldLoad()` (`Misc/GameFlow.cpp:864`) pops the loading package when `SkipFE`;
  the activity is forced to **"QuickGame"** (career is skipped: `!SkipFE && ...IsCareerMode()`),
  then `Sim::Init(activity, mode)`. `SkipFE` is cleared in `CloseWorld` (`GameFlow.cpp:758`).
- **Caveat:** the values are only loaded from a **Joylog replay file** (`Config.cpp:58-80` via
  `LoadConfigItems`, `Joylog.cpp:574`), not from an ini or command line — in the shipped build
  they are the compiled defaults. Nothing user-facing flips it: it has to be set in guest memory
  (the config block/globals) or the config record replayed. For a "start a race now" key or
  startup option, `SkipFE` is the intended mechanism and the cheapest: (a) write the switch plus
  the handful of parameters into the guest's config block, and (b) get
  `TheGameFlowManager.UnloadFrontend()` to fire — either set the globals before
  `MainThreadFunction` reaches its branch, or hook that branch / call the `StartSkipFERace`
  equivalent.

## How the Quick Race menu does it (the menu route)

- `Frontend/MenuScreens/Safehouse/quickrace/uiQRBrief.cpp:230-248` on accept:
  `GRaceDatabase::AllocCustomRace(pSelectedTrack->pRaceParams)` ->
  `FEDatabase->FillCustomRace(race, &raceSettings)` ->
  `SetStartupRace(race, kRaceContext_QuickRace)` -> `FreeCustomRace` ->
  `RaceStarter::StartRace()`.
- `RaceStarter::StartRace()` (`Frontend/RaceStarter.cpp:70`) is only:
  `TheRaceParameters.InitWithDefaults(); bOnlineRace = false; TrackNumber = 2000;`, each player's
  controller config/joyport, then `TheGameFlowManager.UnloadFrontend();`. Everything else (track,
  car, laps, opponents, cops, traffic) lives in `FEDatabase`'s `RaceSettings`
  (`GetQuickRaceSettings(type)` -> `TheQuickRaceSettings[]`, `Frontend/Database/FEDatabase.cpp:979`)
  and the player car stable, plus whatever `GRaceCustom` was registered as the startup race.
- Career races: `GManager::Get().StartRaceFromInGame(raceHash)`
  (`uiRepSheetRaceEvents.cpp:105`).

## Determinism (A/B races)

Both RNGs are deterministic from boot, so a direct-launch race plus a recorded input script is
repeatable:

- `SimRandom` (pursuit/cop logic: spawn timing, roadblock timers, flee choice, helicopter radius,
  speech probability): fixed seeds `0x075BCD15` / `0xF874AF01`, `randSeed` never rewritten, reset
  from `Sim::Init`/`Sim::Shutdown` (`Sim/Common/Simulation.cpp:791,857,879`). Same sequence every
  boot.
- `bRandom` (traffic, particles, sound, menus, race-option randomisation): global seed
  `0x12345678`, seeded once at startup with `bGetTicker() + 0x12345678`
  (`Misc/Main.cpp:129,175`, `bWare/Src/bMath.cpp:4,83-104`); the ticker makes it vary per boot.
  `FEDatabase::GetRandomRaceOptions` (`FEDatabase.cpp:995`) randomises the quick-race "random"
  options from it. **On the 360** the seeding is `sub_823AF308` (called once from the whole-game
  init `sub_823AF408`): state global `0x829043AC` (`bDefaultSeed`, disc initial value
  `0x12345678`) = one `bRandom(1)` step of `bGetTicker() + 0x12345678`; the engine's own replay
  path (`sub_823AF830`, only with the Joylog flags `0x82A2CC84`/`0x82A2CC88` set) restores the
  state from saved data instead. This ticker seed is what made direct-launch opponents and AI
  differ between runs.

## The retail Xbox 360 binary (2026-12-18)

Found in the extracted USA `default.xex` (`image.bin`, base `0x82000000`; addresses are USA; `.data`
is at the same addresses in both PAL discs):

- Only five of the reference's `SkipFE*` values exist in the 360 build (all in `.data`, disc
  defaults as in the reference):

  | global | address | type | disc default |
  |---|---|---|---|
  | `SkipFE` | `0x82A2CD44` | int | 0 |
  | `SkipFETrackNumber` | `0x828FD2C4` | int | 2000 |
  | `SkipFENumLaps` | `0x828FD2DC` | int | 2 |
  | `SkipFENumAICars` | `0x82A2CD60` | int | 0 |
  | `SkipFEPlayerCar` | `0x828FD2C8` | `const char*` | `0x820899D0` `"bmwm3gtre46"` |

- Their only writer is the config text parser `sub_82538C10(name, value)` (bStringHash compare
  `sub_8215D8C8`; values `atoi` `sub_8215DB40`, the car key copied into a 64-byte buffer at
  `0x82A2D778` with the pointer global set to it). It knows `SKIPFE`, `SKIPFEPLAYERCAR`,
  `SKIPFENUMAICARS`, `SKIPFENUMLAPS`, `SKIPFETRACKNUMBER` (and `SKIPMOVIES`, online/network keys).
  Its only caller is `sub_82538950(path)`, an `online.cfg` reader (`NAME=VALUE` lines, default name
  `"online.cfg"` at `0x828F84F8`, up to 2000 bytes). Nothing in the binary names `sub_82538950`
  (only its `.pdata` entry points at it): the shipped game never sets them. `sub_823CE498` clamps
  the config values after load (`sub_823B7470(value, 32, 1)`).
- Boot: CRT entry `0x8262E768` (`sub_8262E760`) → `sub_82441CF0` (game main) starts the thread
  `sub_82441CC8` → `sub_823B0008`, which calls `sub_823AF408` (whole-game init; sets
  `SkipFETrackNumber` to 2000 when it is -1), then `if (SkipFE) sub_822BE238()` else
  `sub_823B4428()` (resets the race-state object at `0x82A39AB8`), then the frame loop calling
  `sub_823AFE20(frameTime)`.
- `sub_822BE238` is the 360's `StartSkipFERace`: it fills `TheRaceParameters` (`0x82C5BEC0`: +0
  TrackNumber, +32 laps, +40 AI cars, bytes +52/+53 start positions `NumAICars+1`/`+2`) from the
  `SkipFE*` globals and calls `sub_822C89F8(2)`. `sub_824729E0` picks the player car from
  `SkipFEPlayerCar` when `SkipFE` is set (else the usual FE car); `sub_824CD9E8` then looks up the
  world marker named `"SkipFEStartPosition"` (`sub_824B9070` hashes the literal, lookup
  `sub_824B8FA8`) as the start position. `sub_823B3600` clears `SkipFE` (the `CloseWorld`
  equivalent); `sub_822BE5B8` sets it to 1 (a method of the race-state object, reached through its
  vtable: no direct caller).
- Track numbers are `TrackInfo` entries loaded from the game data (reference `TrackInfo.cpp`,
  chunk `BCHUNK_TRACK_INFOS`); the reference's own default is 2000 as well, and what each number
  is has not been mapped yet.

### The 360 `SkipFERaceID` and the race list (2026-12-18, after the first in-game try)

- First try (`SkipFE=1`, track 2000, 2 laps, 3 AI, default car, no race id): the game loaded the
  city in **free roam** (safehouse menu reachable, "broken free roam"), i.e. the QuickGame
  activity ran with no race — as the reference does when `SkipFERaceID` is empty.
- `SkipFERaceID` is at **`0x82A2CD48`** (`.data`; `char[16]` as in the reference, the block up to
  `0x82A2CD60` is zero on the disc). Only two readers: `sub_82473920` and `sub_823CE498` (Joylog
  registration, `sub_823B75F8(&0x82A2CD48, 1)`); no direct writer in the binary.
- `sub_82473920` is the 360 `QuickGame::HandleSkipFEOptions`: called from `sub_82473100`
  (`QuickGame::OnBeginState`, state at QuickGame+0x8C = 0 `RACESTATE_LOADING_PLAYERS`) only when
  `SkipFE`; returns if `*(int*)(*(0x82A2CB1C)+44) != 0` (a startup race already exists) or the
  first byte at `0x82A2CD48` is 0. With an id: `sub_82233D80(db, id)` (strlen, hash `sub_8214AC28`,
  `sub_82336830` = `GetRaceFromName`) → `sub_82336A08(db, parms)` (AllocCustomRace) → properties
  (`sub_82356220` hash 0xE8DC5C5 = laps, `SkipFENumLaps` only when `sub_82337F00(parms)` says the
  race loops, else 1; `sub_8233BBB0` traffic density `0x82A2CD74 ? 0 : 0x82A2CD70`; race+24 =
  `SkipFENumAICars`; `sub_8233BC10` difficulty `0x828FD2EC`; `sub_823563B0` cops off;
  `sub_8233a028` finalise) → stored at `*(0x82A2CB1C)+44` (the startup race).
- The other 360 config values `sub_822BE238` copies into `TheRaceParameters`: `0x82A2CD64`
  (direction, 0 = forward), `0x82A2CD68`, `0x82A2CD6C`, `0x82A2CD70` (traffic density),
  `0x82A2CD74` (disable traffic), `0x82A2CD78`/`0x82A2CD7C` (names unknown; `0x82A2CD7C` lands at
  +24 = RaceType), `0x828FD2D8` (1), `0x828FD2E8` (0.5f, oncoming), `0x828FD2EC` (1), plus
  `SkipFENumAICars` and `SkipFENumLaps`. None has a direct store in the binary either (Joylog
  items / defaults only), so the 360 SkipFE path is meant to run on the disc defaults plus the
  five online.cfg keys.
- Race ids are event ids of the `GRaceParameters` table: strings such as `"16.1.0"`, `"16.2.1"`,
  `"3.1.1"` (reference `sDDayRaces = {"16.1.0","16.2.2","16.2.3","16.1.1","16.2.1"}`) in
  `ZZDATA4.BIN` around `0x123cf000`–`0x12450000` next to their route names (`3_1_1_circuit`,
  `6_2_1_p2p`, `1_2_2_sprint`, …). Which id is which Quick Race track is not mapped yet.
- Runtime: `NFSMW_SKIPFE_RACE` (new) fills `0x82A2CD48` (cut to 15 characters, zero padded);
  unset leaves it empty (free roam). `NFSMW_SKIPFE_TRACK` etc. unchanged.

### Fixed bRandom seed (2026-12-19, after the second in-game try)

- Second try (`3d721a9`, `NFSMW_SKIPFE=1 NFSMW_SKIPFE_RACE=3.1.1 NFSMW_SKIPFE_AI=3 ...`): the game
  loaded into **a proper race** (logs `data\logs\2026-12-19_13-00-45.log` … `13-01-54.log`), but
  opponent cars were randomised and their behaviour differed between runs.
- Cause: the ticker-seeded `bRandom` described under Determinism above (`sub_823AF308` →
  `0x829043AC`). `SimRandom` is constants-only on the 360 too: `fastRandom` `0x828FB91C`,
  `randSeed` `0x828FB920`; step `sub_82387578` (+ `sub_823875A0`/`sub_823875D0`/`sub_823876C0`/
  `sub_82391698`); `sub_824650C0` resets them (randSeed `0x075BCD15`, fastRandom `0x3ADE68B1`,
  then `randSeed % 500` steps; nothing names it directly), so it does not vary with the clock.
- Runtime: `SB_HOOK(sub_823AF308)` (PAL: both discs `sub_823AF468`, reloc-equal): after the
  original runs, `game::skip_fe::AfterGameSeed()` writes `SeedState(NFSMW_SKIPFE_SEED)` to
  `0x829043AC` when `NFSMW_SKIPFE=1`. `SeedState` is the `bSetRandomSeed` step:
  `next = v ^ 0x1d872b41; t = next ^ (next >> 5); state = t ^ next ^ (t << 27)`. Default seed
  `0x12345678` (`kDefaultSeed`); `NFSMW_SKIPFE_SEED` takes decimal or `0x` hex. Log:
  `[skipfe] bRandom seeded with 0x..., state 0x..., not the ticker: runs repeat`. Without
  `NFSMW_SKIPFE` the hook leaves the game's ticker seed alone.

### Input recording and playback (2026-12-19, `runtime/hid/input_record.h/.cpp`)

- After the fixed seed the user reported: same cars, similar driving, but AI behaviour differs as
  soon as any button is pressed. So the race input itself has to repeat: `NFSMW_INPUT_RECORD=<file>`
  records player 1's pad, `NFSMW_INPUT_PLAY=<file>` plays it back on a later boot.
- Keyed by the **world stepper** (`[0x82A2CB6C]` + 40, the same count `NFSMW_INPUT_SCRIPT` uses;
  `WorldSteps()` in `input.cpp`, now also `WorldStepCount()` as int64). The stepper's count restarts
  at each load, so a line whose step is below the previous line's is a new world (segments).
- Where: `hid/input.cpp` `CurrentPadLocked()` (called by `XamInputGetState` user 0 and
  `NextKeystroke`). Playing: returns `hid::inputrecord::Read(WorldStepCount(), Pad{})`, the live
  pad / keyboard / `NFSMW_INPUT_SCRIPT` ignored, `t_readSources` = recorded buttons only (no
  keyboard or wheel). Recording: whatever pad the game gets (after deadzone, keyboard, script),
  written as a line only when it changed (or a new world started). Playback wins if both env vars
  are set. `Pad` in `input.cpp` is now `hid::inputrecord::Pad`. `hid::Shutdown()` closes the file.
- File (text, `# SpeedBreaker input recording v1` header): `<world step> <buttons hex> <LT> <RT>
  <LX> <LY> <RX> <RY>`; a line holds until the next; before a segment's first line the pad is
  neutral; the last line holds. Only user 0 is recorded. Cap 1,000,000 lines. Logs: `[input]
  NFSMW_INPUT_RECORD: ...`, `[input] recording: first line at world step N`, `[input] recording to
  ...: N changes`, `[input] NFSMW_INPUT_PLAY: N recorded changes in M world(s) from ...`.
- `tests/input_record_test.cpp` (sb_test `input_record_test`): Format/Parse round trip and bad
  lines, Playback (hold, neutral before the first line, segments on the step going back, repeat
  reads at the same step, Reset), env recording to a file, and playback in a child process (the
  environment is read once per process). `input_record.cpp` does not include `stdafx.h` so the
  test can build it alone. Untested in game yet.
- **Frame pacing (2026-12-19; corrected 2026-12-19 — the earlier `sub_82285F60` identification was
  wrong):** the game's input update is `sub_823A2F90(registry)`, the *first* thing a frame does
  (before the stepper): `sub_823AFE20` (and the no-world variant `sub_823AFD18`) calls
  `sub_823A2AC8` (returns the registry struct at 0x82C60AD8) then `sub_823A2F90`, and only then
  the stepper `sub_823A2348` (0x823AFE84 → `WorldSteps` hook, `sub_823A20C0` runs r30 steps,
  incrementing `[0x82A2CB6C]+40` after each step's tasks). `sub_823A2F90`: if `[registry]` != 0,
  `sub_8239E2B0()`, then (when `[0x82A2CC84]` is 0) `sub_823A2F30(registry)`
  — virtual `+0x10` of every registry object — and `sub_823A3258(registry)`, then `sub_8239E398()`.
  The input device object (vtable 0x82086790, slot +0x10 = `sub_823A4050`) polls there:
  `sub_823A4050` → `sub_823A3D18(r3 = XInput manager, f1 = mftb dt)` → `[vptr+0]` = `sub_8261BBA0`
  (XInput manager: vptr 0x820AFA88, ctor `sub_8261C350`, global pointer at 0x82A2D9E0), which loops
  users 0..3, calls `sub_8262D6B8` (XamInputGetState wrapper, ppc_recomp.180.cpp:216) and writes
  the device state; then per user `[vptr+4]` = `sub_8261BB90` (state object), `sub_823A3A70`. The
  wrapper `sub_8262D6B8` is called only from `sub_8245E850` (XNotify/hotplug pump,
  ppc_recomp.128.cpp:6933) and `sub_8261BBA0`. `sub_82285F60` (later in the frame, 0x823AFF8C,
  followed by `sub_8239F140`) is **not** input: its `sub_82283F88(..., "X360_Pause.fng", ...)` loads
  pause/HUD packages — a frame/UI service. So the pad is polled once a frame before the steps: in
  a 1-step frame step S takes the poll at counter S (normal); in a k-step frame all k steps take
  the one poll at the frame's first counter and the other samples are skipped.
  **Step-driven injection (2026-12-19, `runtime/hid/input_step.h/.cpp`, commit `d961ac6`;
  supersedes `LimitSteps`):**
  the step runner calls the deferred pump `sub_8239F140` after each step's tasks (`bl 0x8239f140`,
  lr 0x823A2198; ctx.r28 = steps left incl. current, ctx.r30 = stepper) and once after the loop
  (lr 0x823A2268); a frame calls it at 0x823AFF90. `SB_HOOK(sub_823A2F90)` saves the registry
  (r3). `SB_HOOK(sub_8239F140)`: when lr == `region::Addr(0x823A2198)`, `ctx.r28.u32 > 1` and
  `hid::inputrecord::Driven()` (Playing || Recording), it sets a thread-local
  `inputstep::PollingStep()` to `[stepper+40]+1`, calls
  `GuestToHostFunction<void>(sub_823A2F90, registry)`, resets it, then runs the original pump.
  `hid/input.cpp`'s `WorldStepCount()` returns `PollingStep()` when >= 0 (else the stepper's
  count), so the injected update's `XamInputGetState` → `Read()` is tagged the next step: every
  step gets its own input update before it at any frame rate, game pacing/step count unchanged.
  `LimitSteps` was removed from `input_record.h/.cpp`, `frame_time.cpp`'s `WorldSteps` hook (stats
  only again) and `tests/input_record_test.cpp` (now checks `Driven()`; also a playback case with
  two lines at one step, later one wins). PAL tables regenerated: ES/DE `sub_8239F140` →
  `sub_8239F118`, `sub_823A2F90` → `sub_823A2F68`, address 0x823A2198 → 0x823A2170;
  `tests/region_addresses_check.py` passes (also with the survey images). Rejected: forcing 1/60 s
  frame time in `GameFrameTime` (sim runs 2x at 120 Hz); `LimitSteps` (dropped steps → at Frame
  Rate 30 recording/playback ran at half speed).

### NFSMW_INPUT_TRACE and where the replay parts (2026-12-20)

- In-game the step-driven build (86AB8A94) still desynced immediately: the pads played back, the
  AI racers did not behave the same and the player crashed into a wall. Diagnostic added in
  `hid/input_step.cpp` / `hid/input.cpp` (`NFSMW_INPUT_TRACE=1`, commit `58bd452`, build
  `SpeedBreaker-8B716178.exe`; install dir has `record_input_trace.bat` / `play_input_trace.bat`,
  same race + seed as `record_input.bat`/`play_input.bat` + the env var). Log lines: `[input]
  itrace <f|i|s> frame=N step=S rem=R bR=%08X sF=%08X sR=%08X` — `f` = frame's own input update
  (`sub_823A2F90`, step = stepper count before the stepper), `i` = injected update (step polled
  for), `s` = pump after a step's tasks (step just finished, rem = steps left incl. it);
  `bR` = bRandom `0x829043AC`, `sF`/`sR` = SimRandom `0x828FB91C`/`0x828FB920`; and `[input] ipoll
  step=S polling=P pad=%04X LT RT LX LY RX RY` per distinct poll. Each `f`/`s` line is followed by
  `[input] itrace v count=N` + ` obj:id48:id148:x,y,z,v2x,v2y,v2z` per listed vehicle (0x82C84D3C /
  count 0x82C84D44; body matrix via [obj+52] else obj+816; raw hex floats, translation at +48..56,
  third axis row at +32..40) — commit `e100acf`, build `SpeedBreaker-BD959323.exe`.
- Traces of a 30 s recorded drive and its playback (`data\logs\2026-12-20_23-45-18.log` record,
  `2026-12-20_23-47-23.log` play; session `files\compare_trace.py`): the pads are identical at
  every one of the 1804 common steps, the injections fire (`i` lines between steps), and
  **bRandom never changes inside a step, only between a frame's last step and the next frame's
  input update** — the frame services (`sub_823AFE20` after the stepper; incl. the whole game loop
  until the next frame). SimRandom never changes at all. So the recorded pads and the per-step
  updates are faithful; the frame's own services are what differ between runs.
- bRandom draw chain from the seeded first value `0x4142DE6F` (index 0): race world starts at
  draw index **8205 in both runs** (loading is deterministic). Record: 2927 race frames, 4
  bunched (4–6 steps: steps 6–9, 37–42, 629–632, 2936–2939), 4780 draws by step 2940. Play: 1801
  race frames, 1 bunched (1797–1800), 1537 draws by step 1803. Draw index at a step's start
  already differs from step ~39 (rec step 43 ix 8210, play step 39 ix 8210) and drifts on.
- Who draws in the frame phase (static reachability from `sub_823AFE20`'s post-step calls, only
  these reach a bRandom reader): `0x823AFA98` (Main_AnimateFrame) → `0x825285C8` etc. →
  `0x825293A0` (SoundConn::UpdateServices) → `0x82528D28` (CarSoundConn::UpdateState) →
  `0x8222C428` (dt timer list) → `0x8222C610` (draws `bRandom(3)` + random duration, 6-state
  machine): the ~1–2 draws every ~6 frames (0.1 s) seen all race; `0x823AFC68` (= `eDisplayFrame`,
  → `0x82441050` render frame → `0x824454F8` → `0x82443088` → `0x824FE588` → `0x824FC078` /
  `0x824FC2C0` / `0x824FC8E8` / `0x824FCB78` / `0x824FD828` / `0x824FE290`, effect/particle
  emitters, and again `0x8222C610`): the **exactly ~600-draw bursts** at the player's spins/crashes
  (rec steps 931, 986, 1834, 2329; play 928, 983, then none after the crash); `0x824E5950` →
  `0x824DB5A8` (CarRenderInfo / CarRender::Init: `CarTimebaseStart = bRandom(1.0f)`); `0x821B93A0`
  → `0x821B8C98` (needs flag `0x828FD314`); `0x823AF830` itself (multiplayer seed sync, flag
  gated). None of the frame's other calls reach bRandom; the stepper (`sub_823A2348`/
  `sub_823A20C0`) reaches none (its step tasks are virtual and the trace shows zero draws in
  steps). Reference bRandom users: AITrafficManager (pattern timers, spawn heading/offset),
  WRoadNetwork (AI turn/shortcut/lane picks), AIVehicle (`fGlueTimer`), EmitterSystem, SoundAI/
  speech, rain, CarRender, CarInfo random parts, EAXSound (`SoundRandomSeed = bRandom(-1)`).
- Hypothesis to test next (not yet proven): either frame-paced frame-service state feeds the
  simulation (bunched frames in the recording change it), or the polluted bRandom stream is read
  by something in a frame service / a step later on. The `itrace v` vehicle fingerprint in the
  recording vs playback logs finds the first step any vehicle's position/orientation differs;
  compare it with the bunched frames and the draw-index differences.
- **First fingerprint run (2026-12-21, build BD959323, one clean pair `2026-12-21_00-29-01.log`
  record / `2026-12-21_00-30-02.log` play, plus an earlier pair `00-26-55`/`00-27-59`): the
  simulation was bit-identical.** Both runs had the same pacing (record 2973 frames for 2976
  steps, play 3866 for 3869; one 4-step frame each, at the very end after the car stopped and no
  more draws happened): all 4 vehicles' id/position/axis hex equal at all 2976 common steps and
  bRandom equal at every step too (draw index 8205 → 13474 in both; the 0.1 s sound draws and
  the ~600-draw crash bursts line up). The step-driven recorder/player repeats a drive exactly
  when the frame pacing matches; the earlier desync run (23-45/23-47) had 4 bunched frames in the
  recording (steps 6–9, 37–42, 629–632, 2936–2939) and none during the race in the playback.
  Note: a 4-step frame at steps 2971–2974 in this record changed nothing, but bRandom was not
  drawn around it (car stopped), so pacing mismatch itself is still untested.
- Jitter diagnostic: `NFSMW_GAME_TIME=0` (frame time as measured, not whole vblanks) makes frames
  run 0/2 steps, i.e. a deliberate pacing mismatch. Install dir has `record_input_jitter.bat` and
  `play_input_jitter.bat` (trace + `NFSMW_GAME_TIME=0`, same race/seed, same build BD959323).
- **Jitter rounds (2026-12-21, build BD959323): a pacing mismatch parts the simulation.** Both
  directions ran (~4,000 steps): jitter recording `00-38-52` (26 multi-step frames, 38 zero-step)
  vs clean playback `00-40-26` (one 4-step frame at the end); clean recording `00-43-47` vs jitter
  playback `00-45-11` (14 multi-step frames, 25 injected polls). Pads identical per step in both
  (0 differences), injections at every extra step. The vehicle state stays bit-identical for
  hundreds of steps and then parts right after a multi-step frame: round 2 at step 937 (the
  3-step frame 934–936: the cars' orientation rows differ by ~1e-5 to 6e-5, then positions grow
  ~5e-4/step, ~1 m after 150 steps, the player stuck by ~1800); round 1 at step 1347 (the 2-step
  frame 1344–1345: player + car 3 first). Earlier multi-step frames (steps 1–4, 615–617, 947–949,
  1022–1024) changed nothing; RNG is not the cause there (in round 1 bRandom was identical
  throughout frames 1637–1656; in both jitter runs the only bRandom draw inside a step was step
  616, between the injected update and the step's pump; the clean sides had none). Open: what a
  multi-step frame changes that the sim then reads. Caveat: `NFSMW_GAME_TIME=0` also drops the
  whole-vblank time snapping (frame ms then 16.4–17.0 instead of k/60), so these rounds do not
  separate "frame services once per k steps" from "unsnapped frame dt"; the earlier failing trace
  (23-45) was snapped and still desynced.
- **The `itrace v` fingerprint is only fresh at frame boundaries**: the vehicles' body matrices
  are the WorldConn references, published once per frame (`WorldBodyConn::Update(dT)`, after the
  whole frame's steps), so the `s` lines inside a multi-step frame show the state after the
  frame's last step — compare only `f` lines, by step count.

### The simulation step and the frame clock (2026-12-21)

- **The simulation always advances in fixed 1/60 s steps; the frame rate only decides how many
  steps a frame runs.** Reference: `Scheduler::Init(0.016666668f)` (`Misc/Main.cpp:208`, the
  scheduler's base schedule step); `SimSystem::UpdateFrame` (`Sim/Common/Simulation.cpp:600-640`)
  sets `mTimeStep = mScheduleStep * mSpeed` (`mSpeed` from `Sim::ITimeManager::OnManageTime`,
  which QuickGame implements — a time manager can scale sim speed, e.g. slow motion; not checked
  on 360), advances `Sim::Internal::mTime`/`mTick` and runs `SimTask::UpdateAll(mTimeStep,
  frame_time)` (tasks `dT_sim / mRate`; TASK_FRAME_VARIABLE tasks bank `dT_render`). 360: stepper
  `sub_823A2348` takes elapsed from the ticker (`0x8262E428`) minus `[stepper+20]`, divides by the
  step duration `[stepper+32]` (stored once at boot, 1/60 s; `runtime/game/frame_time.cpp`),
  runs `floor` steps (`sub_823A20C0`; capped at 6 by the runner), keeps the remainder at
  `[stepper+28]`, returns `steps * step` as the frame's `game_dT` to `sub_823AFA98`
  (Main_AnimateFrame). `NFSMW_GAME_TIME=1` (default) snaps each frame's time to whole vblanks
  (steps per frame = vblanks); `=0` uses the measured frame time (jittery 0/2 steps). Frame Rate
  30 = 2 steps a frame (guest vblank divider); a hitch catches up 2–6 steps in one frame; below
  ~10 fps the 6-step cap makes the world fall behind real time; pause/staging = 0 steps. So every
  step's dt is identical and recorded input can be keyed by world step.
- **What *is* frame-rate dependent is the frame services**: after the stepper the frame runs
  `Main_AnimateFrame` (`sub_823AFA98`: WorldConn/SoundConn/RenderConn services, camera, emitter
  system), `eDisplayFrame` (`sub_823AFC68`) and the rest of the main loop **once per frame with
  dt = steps × 1/60**; the frame's real-time users get r3 from the main loop's measurement
  (`0x823C6500`; `AdvanceRealTime` `0x823C66C8` advances the 4000 Hz tick counter `0x82A399AC`
  and `RealTimeFrames`). This per-frame grouping (and the frame-paced bRandom draws: emitters,
  sound state machine) is what parts replays when pacing differs.
- **Proposed fix, not implemented (decided direction 2026-12-21): replay the recording's frame
  clock.** Record per frame `(world step count before the frame, steps the frame ran, frame time
  r3 in 16.16 ms)`, e.g. in a sidecar `race_input.frames` (the pad format stays as is; old
  recordings replay with today's behaviour); on playback, for each frame whose world step count
  equals the next recorded entry, set r3 to the recorded value in `GameFrameTime` (after the
  runtime's own logic; the `AddToClock` destructor then books the recorded ms). That reproduces
  the recording's frames-per-steps, the frame-service dt, the tick counter/RNG draws, i.e. the
  matched-pacing condition in which replay is bit-identical (runs 19/clean jitter round). Semantics:
  world speed stays 60 steps per simulated second; the replay runs at the recording's *pacing*
  (real-time speed if the host holds it; a slower host plays the world in slow motion because each
  frame is given the recorded ms; a faster host gets no benefit). **Not for benchmarking**: for
  comparing devices keep a pads-only playback switch (clock replay off / `NFSMW_INPUT_PLAY_CLOCK=0`):
  identical input per world step, the device's own frame rate — the sim may part after a
  multi-step frame (steps 937/1347 in the jitter rounds) and bRandom drifts once a frame-paced draw
  shifts, so compare a bounded segment or per-frame `[perf]` timings from a deterministic replay.

### Races with no human-driven car (4 AI vehicles) — 2026-12-21

- The 360 SkipFE path carries only 5 globals (no player count; `TheRaceParameters` always has
  player 1), so "no player at all" is not a SkipFE setting.
- The player's car is an `AIVehicleHuman` (behavior factory ctor `sub_820FF418`, instance 2304
  bytes; `AIVehicleHuman::Update` = `sub_820FFCC8`). Its `IHumanAI` subobject is at +2256 (0x8D0),
  vtable 0x82066354: slot 3 `GetAiControl` `sub_820FF3A0` (reads byte +2264), slot 4
  `SetAiControl` `sub_820FF938` (ClearGoal `sub_82101418`, SetGoal "AIGoalRacer", set the byte,
  post EEnableAIPhysics event; goal = AIActionRace + AIActionGetUnstuck); `bAiControl` +2264
  (0x8D8), moment radius +2284, `mWrongWay` +2288; `UpdateWrongWay` = `sub_820FF730`;
  `AIVehicleRacecar::Update` = `sub_8210A390`. Update starts with
  `if (bToggleAiControl) { SetAiControl(!GetAiControl()); bToggleAiControl = 0; }`, then
  `if (GetAiControl()) AIVehicleRacecar::Update(dT)` instead of the human path.
  `bToggleAiControl` is the global byte at **0x82A2BD93** (USA/PAL es/de the same).
- Runtime: `NFSMW_SKIPFE_PLAYER_AI=1` (plus `NFSMW_SKIPFE_PLAYER_AI_STEP`, default 630 world
  steps of the race world — just after the staged start, ~10 s in): `SB_HOOK(sub_820FFCC8)` calls
  `game::skip_fe::BeforePlayerUpdate()`, which writes 1 to 0x82A2BD93 once when the stepper's
  count reaches the step; the original update flips AI control on that same call. Log: `[skipfe]
  player car handed to the game's AI driver at world step N`. With `NFSMW_SKIPFE_AI=3` that makes
  four AI cars. Built `SpeedBreaker-628492EE.exe` (commit 8c6328d, PAL tables regenerated:
  ES/DE `sub_820FFCC8` = same address, 0x82A2BD93 same); install dir `run_skipfe_ai4.bat`.
  Not yet tried in game (2026-12-21).

## Runtime: NFSMW_SKIPFE* launch values (`runtime/game/skip_fe.h/.cpp`)

- `game::skip_fe::ApplyAtLaunch()` is called in `main.cpp` right after
  `game::black_edition::ApplyAtLaunch()` (image loaded, release chosen, before any guest code):
  it writes the globals above (the car key, when given, into `0x82A2D778` and the pointer at
  `0x828FD2C8` to it — as the game's parser does; the race id, when given, into `0x82A2CD48`) and
  logs `[skipfe] direct race launch on: race "...", track N, L laps, K AI cars, traffic T%,
  difficulty D, cops on|off, heat H, player car "..."`.
- Environment variables: `NFSMW_SKIPFE=1` turns it on (unset or `0`: nothing is written);
  `NFSMW_SKIPFE_TRACK` (SkipFETrackNumber), `NFSMW_SKIPFE_LAPS` (SkipFENumLaps),
  `NFSMW_SKIPFE_AI` (SkipFENumAICars) are decimal integers; `NFSMW_SKIPFE_CAR` a car key (cut to
  63 characters); `NFSMW_SKIPFE_RACE` the race id (cut to 15 characters; empty: free roam);
  `NFSMW_SKIPFE_SEED` the fixed `bRandom` seed, decimal or `0x` hex (default `0x12345678`);
  `NFSMW_SKIPFE_TRAFFIC` (SkipFETrafficDensity, the race's traffic in percent 0..100, clamped;
  default 0 = none) and `NFSMW_SKIPFE_DIFFICULTY` (SkipFEDifficulty, opponent AI 0 easy /
  1 medium / 2 hard, clamped; default 0) — added 2026-12-23 (see "SkipFE race settings" below);
  `NFSMW_SKIPFE_COPS` (cops in the race) and `NFSMW_SKIPFE_HEAT` (base heat level 1..7, clamped;
  default 1) — added 2026-12-24 (see "SkipFE cops and heat" below).
  Anything unset keeps the disc's default; a value that is not an integer is ignored.
  Header-only parsing (`FromEnvironment`), `tests/skip_fe_test.cpp`.
- The `.data` addresses are in `pal_es_addresses.inc` / `pal_de_addresses.inc` as
  `.data (same layout)` (same address in the PAL discs).
- Status (2026-12-19): `SkipFE=1` with no race id boots into **free roam** (user test `a60fa25`;
  log `data\logs\2026-12-18_15-20-09.log`): the main loop (`sub_823B0008`) takes the SkipFE branch
  (`sub_822BE238` fills `TheRaceParameters`), the world loads as activity `QuickGame`
  (`sub_823B3E38`), and QuickGame finds no startup race. With `NFSMW_SKIPFE_RACE=3.1.1` the game
  loads **a proper race** (user test `3d721a9`; logs `data\logs\2026-12-19_13-00-45.log` …),
  but opponents were random and their behaviour differed between runs → the fixed `bRandom` seed
  above. User test of the seed fix (`f76dd0d`): the same cars and similar driving, but AI
  behaviour differs as soon as any button is pressed → input recording/playback above.
- Status of the input recorder (2026-12-19): code + `tests/input_record_test.cpp` committed
  `06da905`; clean build `SpeedBreaker-39D6CFB0.exe` (exe SHA-256 39d6cfb0…). Install folder
  launchers: `run_skipfe.bat` (no recording), `record_input.bat` (`NFSMW_INPUT_RECORD=race_input.txt`),
  `play_input.bat` (`NFSMW_INPUT_PLAY=race_input.txt`), all `NFSMW_SKIPFE_RACE=3.1.1`,
  `NFSMW_SKIPFE_SEED=0x12345678`. **Frame pacing: `LimitSteps` (commit `ca582f2`, build
  `SpeedBreaker-15F132C9.exe`) was never tested in game and is superseded by the step-driven
  injection above (build `SpeedBreaker-86AB8A94.exe`, SHA-256 86ab8a94…, installed; `record_input.bat`
  / `play_input.bat` now run it; `input_record_test`, `motion_camera_test`, `shader_patch_test` and
  `region_addresses_check.py` pass). In-game test of recording vs playback (and of a run with a
  framerate dip / Frame Rate 30) pending.** Open: whether a recorded drive plus the fixed seed
  makes runs repeat exactly (if behaviour still varies, look for another clock-seeded source:
  SimRandom is constants-only, see above), and whether playback lines up across runs (it depends
  on the same worlds loading in the same order and the same world-step counts; frame pacing is
  handled by the step-driven injection above). "Which id is which track" is answered below
  (2026-12-23): Rockridge & Union is `14.2.3` (reverse sprint).

## Track and race ids (2026-12-23)

Extracted into `docs/TRACK_IDS.md` (generated by `scripts/extract_race_ids.py <dump>/NFS`):
all 255 race event ids (`NFSMW_SKIPFE_RACE`) with the game's localised track name, and the
TrackInfo table (`NFSMW_SKIPFE_TRACK`). Script and tables tested against the USA dump in the
game folder (`data/game/NFS`).

- **The 360 data files are little-endian**, not big-endian: `NFS\ZDIR.BIN` is 1390 records of
  24 bytes LE `{nameHash, fileNumber, localSector, totalSector, size, checksum}` (`localSector *
  2048` in `ZZDATA<fileNumber>.BIN`; hash = `bFileGetFilenameHash`, h*33+upper(c) from
  0xFFFFFFFF, '/'→'\'); bChunk headers and payloads in the big files are LE too (the 360 loaders
  byte-swap with `lwbrx` / `lhz`+swap). Only the `.vlt` chunk stream inside
  `GLOBAL\GAMEPLAY.BIN` is big-endian.
- **TrackInfo** (`NFSMW_SKIPFE_TRACK`): `GLOBAL\GLOBALB.BUN`, bChunk `0x00034201` (bytes
  `01 42 03 00` + LE size), USA raw offset `0x134504d0` in `ZZDATA4.BIN`; 18 entries of `0x120`
  bytes, fields LE at the GC `TrackInfo.hpp` offsets. 360 loader `sub_824B9160` / unloader
  `sub_824B93C0`; its chunk-loader table entry sits at `0x8290B1A0` (16-byte entries
  `{id, loader, unloader, 0}`). `NumTrackInfo = size / 0x120` (magic `0x38e38e39`). Entries:
  `2000` "Most Wanted World" (`Location2\Track_2000`, region L2RA, UsageFlags 0x71 =
  circuit|free run|tournament|lap knockout) is the city every race event runs in; the other 17
  are leftovers with no data on the disc: `2200` CG Visual Target, `2400` XBox2 Test, `2401`
  PS2 Comparison, `2700` 27XX - Speedway Racing, `2701`-`2705` Speedway Industrial #1-5, `2706`
  Speedway Dyno Testing, `2707` SW Circuit/URL Tune, `2708` SW Drift/StreetX Tune, `2709` SW
  Drag Tune, `2801` FX Testing, `2901` (2901) Whitey's World, `2902` Xenon Snapshot, `5400`
  (5400) Carbon. ZDIR only has `TRACKS\L2RA.BUN` (1.2 MB), `TRACKS\STREAML2RA.BUN` (481.8 MB)
  and `Tracks\StreamL2RA_Perm.bun` (132.6 MB) — no L2RG/L2RY/L2RZ/L2RX/L5RD bundles — so
  **`NFSMW_SKIPFE_TRACK=2000` is the only value that loads**.
- **Races** (`NFSMW_SKIPFE_RACE`): `GLOBAL\GAMEPLAY.BIN` is an AttribSys VPAK (LE header:
  `VPAK`, 272 entries of 0x14 bytes); 255 `gameplay` collections (class key 0x5cea9d46) carry an
  `EventID` (attr 0xA78403EC) — one per race, spread over vaults `gpcore` (25), `race_bin_01`..
  `race_bin_15`, `race_bin_challenge(_tollbooth)`, `race_bin_collectors`, `race_bin_opm`. A
  vault's `.vlt` is a BE chunk chain `DepN`/`StrN`/`DatN`/`ExpN`/`PtrN`; `ExpN` exports are
  `CollectionLoadData` collections (AttribEntry 12 bytes `{key, mData, mType u16, nodeFlags,
  entryFlags}`; flags 0x20 = by-value, value inline in mData). Text/vector entries are pointers
  fixed up by `PtrN` entries (12 bytes, all type 3 index 1 in these vaults = offset in the
  vault's `.bin` `StrE` blob). Useful attributes: `gameplayvault` (0x93FD9FDA) = the VPAK vault
  that holds the race's checkpoints (`3_1_1_circuit`), `Region` (0xCB01E454: city/coastal/
  college), `NumLaps` (0x0EBDC165), `RaceLength` (0x7C11C52E, m), `Name`, `EventIconType`.
  Reverse events carry `.r` in the EventID (e.g. `3.1.1.r`) and a `..._r_...` vault; 8.3.2,
  13.2.2 and 14.2.3 use a `_r_` vault without `.r` in the id (8.3.2's `gameplayvault` is
  `13_3_1_r_lap_ko` in the data). 70 of the 255 are Challenge Series (19.8.x), 6 are unused
  test events (`MaxLoad`, 20.1.1, 20.2.1, 20.2.2, 20.5.1, 20.8.1), plus 99.1.1, 1.8.1 epic
  pursuit, 16.1.0 partial D-Day and 16.8.1 NIS shell.
- **Track names**: `LANGUAGES\ENGLISH.BIN` is bChunk `0x39000`; `LanguageChunkHeader` at
  file +8 = `{hist 0x10, 4520 records, records 0x1814, strings 0xA554}`. Records are
  `{FEHashUpper(label), packed offset}`; `CalcLanguageHash("TRACKNAME_", race)` is
  `FEHashUpper("TRACKNAME_" + EventID with '.'→'_')` — e.g. `3.1.1` = "Omega & Industries",
  `3.1.1.r` = "Oil Refinery", `14.2.3` = "Rockridge & Union", `16.2.1` = "Riverfront & Marina".
  Strings are `WideCharHistogram`-packed (`UnpackString`: byte ≥ 0x80 → `entries[b]`, or a 2-byte
  `entries[entries[b]*0x80 + b2 - 0x80]` when `entries[b] < 0x80`). 175 of 255 events resolve;
  34 TRACKNAME records have no race collection (cut drag events etc., listed in the doc).
- **Track maps (2026-12-23)**: each event's map picture is the texture
  `FEHashUpper("TRACK_MAP_" + EventID with '.'→'_')` (`CalcLanguageHash("TRACK_MAP_", race)`,
  `uiTrackMapStreamer.cpp`) in the streaming texture pack `TRACKS\L2RA\TrackMaps.bin` (ZDIR
  hash `0x0d83357d`, `ZZDATA5.BIN` local sector 8758, 54,585,216 bytes). A `0xB3300000` pack:
  `0xB3310000` info (`0x33310001` TexturePackHeader "TRACKMAPS", `0x33310002` 297 name-hash
  keys, `0x33310003` 297 `eStreamingEntry` of 0x18 bytes `{NameHash u32, ChunkByteOffset u32,
  ChunkByteSize i32, UncompressedSize i32, UserFlags u8, Flags u8, RefCount u16, ChunkData}`,
  offsets from file start) and `0xB3320000` data (`0x33320003`). Every entry is a JDLZ block
  (same decoder as `Jdlz()` in `runtime/gpu/texture_override.cpp`) unpacking to 524444 bytes:
  1024×1024 DXT1 (BC1) image, 524288 bytes, then `TextureInfo` 0x7C at 0x80000 (`DebugName` =
  `TRACK_MAP_...`, `NameHash` = FEHashUpper of it, 1024×1024, `ImageCompressionType` 34 =
  TEXCOMP_DXTC1, 1 mip) + 0x20. The image is **Xenos tiled 2D, endianness 1 (8in16)**: block
  (x, y) at byte offset `tiled2D(x, y, pitch 256 blocks, bppLog2 3)` of `renderer.cpp`'s untile
  shader, each 32-bit word `swapWord(w, 1)` before a plain BC1 decode (linear = noise; e0/e2/e3
  endiannesses and untiled decodes are wrong — e1 is the real dark satellite map with the route
  in white). 248 of 255 events have a map; none for `16.8.1`, `20.1.1`, `20.2.2`, `20.5.1`,
  `20.8.1`, `99.1.1`, `MaxLoad`. The 49 other entries are `TRACK_MAP` (world map, no route),
  `TRACK_MAP_UNLOCK_1/2`, `TRACK_MAP_E3DEMO`, `TRACK_MAP_OPM` and cut routes (`TRACK_MAP_1_7_1`,
  `TRACK_MAP_7_7_3_R`, `TRACK_MAP_13_4_1_0`, ...). Extracted to `docs/track_maps/<event id>.png`
  (248 PNGs, 512×512 bilinear-halved from the native 1024×1024, 53.1 MB) by
  `scripts/extract_track_maps.py <dump>/NFS` (numpy + Pillow; `OUTPUT_SIZE` 512).

## SkipFE race settings: traffic, difficulty, cops (2026-12-23)

Static read of the 360 image (`/image.bin`, every function via a Ghidra decompile tree) for the
three settings asked about. `FUN_82473920` is the 360 `QuickGame::HandleSkipFEOptions` (the
`SkipFERaceID` path; called from `FUN_82473168`, the QuickGame state machine). It reads plain
`.data` globals (all writable at launch; shipped values in brackets):

- `SkipFERaceID` 0x82A2CD48 [""], `SkipFENumLaps` 0x828FD2DC [2], `SkipFENumAICars` 0x82A2CD60 [0],
  `SkipFETrackDirection` 0x82A2CD64 [0] (`== 1` → reversed), `SkipFEDisableTraffic` 0x82A2CD74 [0],
  `SkipFETrafficDensity` 0x82A2CD70 [0], `SkipFEDifficulty` 0x828FD2EC [0]. The Joylog config list
  (`FUN_823ce498`) registers these as SkipFE, SkipFETrackNumber, SkipFENumPlayerCars (0x828FD2D8),
  SkipFENumAICars, SkipFENumLaps, SkipFERaceType (0x82A2CD78), SkipFEMaxCops (0x82A2CD68),
  SkipFEHelicopter (0x82A2CD6C), SkipFETrafficDensity, SkipFETrafficOncoming (0x828FD2E8, 0.5f),
  SkipFEDifficulty, ..., SkipFERaceID — no SkipFEDisableCops entry.

`HandleSkipFEOptions` builds the GRaceCustom like the GC source (`FUN_82336a08` =
`AllocCustomRace`), but the cop line is unconditional:

- `SetTrafficDensity(SkipFEDisableTraffic ? 0 : SkipFETrafficDensity)` — `FUN_8233bbb0` →
  gameplay attribute `TrafficLevel` 0xC64BC341 = value (percent). `FUN_8233bc10` =
  `SetDifficulty(SkipFEDifficulty)` → attribute `DifficultyLevel` 0x88A7E3BE = 33 (0 = Easy),
  66 (1 = Medium), 100 (2 = Hard), 0 otherwise. `mNumOpponents` (race+0x18) = SkipFENumAICars.
  NumLaps attr 0x0EBDC165 = looping ? SkipFENumLaps : 1. The setters go through `FUN_82356220`.
- attribute `CopsInRace` 0x3918E889 = false, **unconditional** (`FUN_823563b0(uVar2, 0x3918e889,
  &0, 0)`; no global load, no branch — the GC `if (SkipFEDisableCops)` is gone in 360).

Answers (360 retail image):
- **Traffic amount: changeable by a global.** Write `SkipFETrafficDensity` 0x82A2CD70 (0..100) at
  launch → race `TrafficLevel` attr. `SkipFEDisableTraffic` 0x82A2CD74 nonzero forces 0 and also
  makes `AITrafficManager::Construct` (`FUN_820e6aa0`) return null: it is still
  `if (SkipFE && SkipFEDisableTraffic) return nullptr;` on 360. 0x82A2CD70 is read ONLY by
  `HandleSkipFEOptions` (and the Joylog list) on 360 — the GC `ComputeDensity` SkipFE branch
  reading the global directly is not there; the race attribute is the only channel. Default 0 =
  no traffic.
- **Opponent AI difficulty: changeable by a global.** Write `SkipFEDifficulty` 0x828FD2EC
  (0/1/2) at launch → `DifficultyLevel` 33/66/100. (GC `AIPerpVehicle::ComputeSkill` indexes
  `Tweak_QuickRaceSkills` {0.15, 0.4, 1.0} / `NoGlue` {0.15, 0.4, 0.8} with
  `raceparams->GetDifficulty()`; both arrays are on the 360 disc at 0x820639B0 / 0x820639BC.)
  Default 0 = Easy.
- **Cops: NOT changeable by a global.** Hard-disabled twice on 360: `CopsInRace=false` written
  unconditionally by `HandleSkipFEOptions`, and the `AICopManager` constructor `FUN_820ea958`
  sets `mDisableCops` 0x82A2BD94 = `(SkipFE != 0)` (GC: `SkipFE && SkipFEDisableCops`; there is
  no SkipFEDisableCops global on 360). The only other writer is `MessageSetCopsEnabled`
  (`0x820ec5b0`: `mDisableCops = (copsEnabled == false)`). Enabling cops needs hooks: leave the
  race's own CopsInRace value (or set it back via the attr) and clear 0x82A2BD94 after the cop
  manager is built (or patch the ctor). `SkipFEMaxCops` 0x82A2CD68 and `SkipFEHelicopter`
  0x82A2CD6C still cap the cop/heli counts in the ctor when > 0.
- **Implemented (2026-12-23)**: `NFSMW_SKIPFE_TRAFFIC` (0..100, clamped; default 0) writes
  `SkipFETrafficDensity` 0x82A2CD70 and `NFSMW_SKIPFE_DIFFICULTY` (0 easy, 1 medium, 2 hard;
  clamped; default 0) writes `SkipFEDifficulty` 0x828FD2EC — plain global writes in
  `ApplyAtLaunch` (`skip_fe.h/.cpp`: `Launch::trafficDensity` / `Launch::difficulty`,
  `kTrafficDensity` / `kDifficulty`; log line adds `traffic T%, difficulty D`). No hooks needed:
  the globals are read when HandleSkipFEOptions builds the race. `tests/skip_fe_test.cpp` covers
  defaults, values, clamping and bad input; `region_addresses_check.py` passes for pal-es and
  pal-de (both addresses added to the `.data (same layout)` tables). Build 2026-12-23 21:52:
  `SpeedBreaker-boot.exe` in the game folder (boot-to-race `build\windows`, exe SHA-256
  F3CC7524CA95903947414589AEE9AC92C84C6FC0C46B2B50B787D25E8B03BAF8), `skip_fe_test` and
  `input_record_test` pass. **User-tested in game 2026-12-23**: `NFSMW_SKIPFE_TRAFFIC=30` and
  `NFSMW_SKIPFE_DIFFICULTY=2` with race 3.1.1 — log line `[skipfe] direct race launch on: race
  "3.1.1", track 2000, 2 laps, 3 AI cars, traffic 30%, difficulty 2, player car "bmwm3gtre46"`,
  traffic and difficulty take effect. Cops still off (unchanged).
- **Upstream's "Cops in Quick Race" (v0.2.4, PR #82) is the menu route only**:
  `runtime/game/quick_race_cops.cpp/.h` + `tests/quick_race_cops_test.cpp` (in this worktree too,
  inherited from v0.2.8; v0.2.5 made the five setup hooks plain `SB_HOOK`s). It adds a COPS
  On/Off row to Quick Race > Custom Race's options (single player, not drag/split screen/LAN/
  online; `NFSMW_QUICK_RACE_COPS=0` removes it) that toggles byte +12 ("cops in race", default 0)
  of the selected race type's 24-byte settings block at FEDatabase `0x82A2C684 + 28 + 24*type`
  (byte +9 = heat level, default 1, bumped to 1 when cops are switched on). No race code is
  changed: a `FEToggleWidget` with a custom vtable (Track Direction's slots in guest heap) is
  appended by hooks on the UIQRTrackOptions setups (sprint `0x825621A8`, circuit `0x82561F00`,
  lap knockout `0x82562620`, speedtrap `0x825629B8`, tollbooth `0x82562C48`), Track Direction's
  Act `0x825616E8` / Draw `0x825617E8` draw/toggle it, and a `FillCustomRace` (`0x822C4FB8`) hook
  zeroes the byte for split screen. The game's own `cFrontendDatabase::FillCustomRace`
  (`sub_822C4FB8`, verified in the 360 image) then does the race side: settings **+12 → attr
  `CopsInRace` 0x3918E889** (`FUN_823563b0`), and **if +12 != 0, byte +9 → `*(u32*)(race + 0x20)`**
  (forced heat level); +8 → `SetDifficulty` (`FUN_8233bc10`); +4 → NumLaps attr 0x0EBDC165;
  +7 → race+0x18 opponents; +0xa → `TrafficLevel` attr 0xC64BC341 (1→10, 2→30, 3→50, else 0);
  +5 == 1 → reversed (race+0x1C). The SkipFE path does not use FillCustomRace
  (`HandleSkipFEOptions` writes the same attributes itself, `CopsInRace` always false), and in
  normal quick races SkipFE is 0 so the AICopManager ctor leaves `mDisableCops` 0. So the
  upstream Cops row does not give SkipFE races cops; a SkipFE race would need the same race-side
  inputs (CopsInRace attr true, heat at race+0x20) plus something for `mDisableCops`.

## SkipFE cops and heat (2026-12-24)

Implemented `NFSMW_SKIPFE_COPS` and `NFSMW_SKIPFE_HEAT` (boot-to-race worktree, built +
installed `SpeedBreaker-boot.exe`, exe SHA-256 `40B5BB958BBB78476578FF46A2C6520C501048AEE24E4E0CCDA630C891D02053`;
**not yet tested in game**). 360 image facts found while designing it (Ghidra, `/image.bin`):

- **GRaceCustom layout (360)**: allocated by `AllocCustomRace` `FUN_82336a08` from a pool at
  `0x82a39680`, size 0x24, ctor `FUN_8233b2d0(race, parms)` copies the GRaceParameters.
  `+0x14` mRaceActivity, `+0x18` mNumOpponents, `+0x1C` mReversed (bool), `+0x1D`
  mFreedByOwner (bool), `+0x20` **mHeatLevel** (int); `GetRaceType` getter `FUN_8233a028`.
  `mStartupRace` is `*(GRaceDatabase 0x82A2CB1C + 0x2C)`, context at +0x30 (HandleSkipFEOptions
  stores 0 = QuickRace). GRaceDatabase `GetRaceFromName` = `FUN_82233d80`, `FreeCustomRace` =
  `FUN_82336bd0`. `FUN_82356220` = `GRaceCustom::SetAttribute(Key, const int&, Key)`,
  `FUN_823563b0` = the bool overload; `FUN_8233bbb0` SetTrafficDensity, `FUN_8233bc10`
  SetDifficulty.
- **Attribute reads are virtual methods** (table at 0x820c0700.., e.g. 0x823380e0 at
  0x820c0808). GRaceParameters getters either test `GRaceIndexData::mFlags` at
  `*(parms+4)+0x18` (bit 0x800 CopsInRace, 0x1000 ScriptedCopsInRace, 0x10000
  CollectorsEditionRace, ...) or read the gameplay attribute through `*(parms+8)+4`:
  GetCopsEnabled `0x823380e0` (CopsInRace 0x3918E889), GetCollectorsEditionRace `0x82338360`,
  GetIsPursuitRace `0x82337c80` (PursuitRace? key 0x8cb01abf), GetUseWorldHeatInRace `0x82338568`
  (0x45f2AD6C), GetForceHeatLevel `0x823385e0` (int attr 0xE4211F4F), GetMaxHeatLevel `0x82338478`
  and GetMaxRaceHeatLevel `0x82338658` (float attr 0xF5A03629), GetCopDensity `0x8233a738`
  (index `+0x2a` mCopDensity; else CopDensity attr 0xDBC08D32, 0 -> CopsInRace ? 1 : 0, otherwise
  1/2/3 by 34/67 thresholds), GetDifficulty `0x8233a6a0` (0x88A7E3BE: <34 -> 0, <67 -> 1, else 2),
  GetTrafficDensity `0x8233a628` (0xC64BC341). `GRaceParameters::GenerateIndex` `0x82339698`
  fills the flags + mCopDensity.
- **AICopManager ctor `FUN_820ea958`**: `mDisableCops` 0x82A2BD94 = `(SkipFE switch 0x82A2CD44
  != 0)` (retail GC's `&& SkipFEDisableCops` folded away); when `SkipFEMaxCops` 0x82A2CD68 or
  `SkipFEHelicopter` 0x82A2CD6C > 0 it caps mMaxActiveCopCars / mMaxActiveCopHelicopters
  (`puVar2[0x26]`, `puVar2[0x28]`). `MessageSetCopsEnabled` `0x820ec5b0`: `mDisableCops =
  (copsEnabled == false)`. The only readers of 0x82A2BD94 are `AICopManager`
  (`VehicleSpawningEnabled` `0x820eb6a8` region) and `FUN_8249d670`/`FUN_824a22b0`; two tiny
  writers set it 0 (`0x8232e1f8`, and `GRaceStatus` `FUN_82330238` at race setup, which also
  stores 0 to GRaceStatus+0x1A28, +0x1A30, +0x1A24, 2 to +0x1A2C and 1.0f to 0x82A2D6A0 when
  not IsPursuitRace).
- **AIPursuit constructor** (~`0x82113b00`, reads `GRaceStatus` 0x82A2CB18: mRaceContext +0x1A2C,
  mRaceParms +0x1A30, mRaceBin +0x1A34): same heat logic as the GC source — Career(2): final
  epic chase (`FUN_820e5f28`) 6.0/6.0 else race bin base/max heat; QuickRace(0) &&
  !IsChallengeRace (`FUN_820e5e58`): base 1.0, max 5.0; otherwise bin base/max/scale, then if
  GetUseWorldHeatInRace -> base=GetForceHeatLevel, max=GetMaxRaceHeatLevel, scale=1, else
  max = min(GetMaxHeatLevel, max).
- **`AIVehicleRacecar::PrepareForRace` `0x8210a060`** reads `rpi+0x1C` HeatLevel and calls
  (virtual slot 8 of r28-0x70) SetHeat(max(HeatLevel, 1.0f)); so the race-start heat is what
  picks `pursuitlevels` (`AIPerpVehicle::SetHeat` -> pursuitescalation racetable(heat-1) while
  racing a non-pursuit race).
- **Black Edition challenge 19.9.70** (`race_bin_challenge` vault, event 19.9.70): bools are
  stored `0x01000000`; CollectorsEditionRace=true, ChallengeSeriesRace=true, InitiallyUnlocked
  =true, ForceHeatLevel=7, MaxHeatLevel=7.0f, LocalizationTag=70, Reputation=500000,
  ThreshholdValue=500000.0f, CashValue=0 (no UseWorldHeat, no PursuitRace attr). Its English
  text is the "supercharged Heavy SUV's" Black Edition challenge.

**Implementation** (`runtime/game/skip_fe.h/.cpp`): `Launch::copsEnabled` (`NFSMW_SKIPFE_COPS`,
non-empty and not "0") and `Launch::heatLevel` (`NFSMW_SKIPFE_HEAT`, clamped 1..kMaxHeatLevel=7,
default 1). Two new hooks:

- `SB_HOOK(sub_82473920)` (HandleSkipFEOptions): after the original, with cops on read
  `race = *(*(0x82A2CB1C) + 0x2C)` and do what FillCustomRace does: call
  `FUN_823563b0(race, 0x3918E889, &1, 0)` (CopsInRace true) and `FUN_82356220(race, 0xE4211F4F,
  &heat, 0)` (ForceHeatLevel attr = heat, which is what the challenge events carry) and store
  `*(u32*)(race + 0x20) = heat` (mHeatLevel). The value arguments live in an 8-byte guest
  buffer (`g_userHeap.Alloc` + `g_memory.MapVirtual`). Log: `[skipfe] cops on, heat N: race
  0x........ has CopsInRace true, ForceHeatLevel N, mHeatLevel N` (or `[skipfe] cops on, but no
  SkipFE race was built to give them to`).
- `SB_HOOK(sub_820EA958)` (AICopManager ctor): after the original, with cops on store 0 to
  `0x82A2BD94` (mDisableCops) once; log `[skipfe] AICopManager built with cops disabled
  (SkipFE): mDisableCops cleared for the cops-on race`.
- Region tables regenerated with `survey/region_map.py table` from the PAL images in the
  previous session's `files\skeletal-pal-survey\{usa,es,de}` (also added the two hand-added
  2026-12-23 `.data` rows the generator did not know): ES `sub_820EA958`->`sub_820EA958`,
  `sub_82473920`->`sub_82473A88`; DE `sub_820EA958`->`sub_820EA958`, `sub_82473920`->
  `sub_82473A88`; `0x82356220`->`0x823561F8`, `0x823563B0`->`0x82356388` (PAL-ES);
  0x82A2BD94/0x82A2CB1C same in PAL (.data). `region_addresses_check.py` passes pal-es and
  pal-de. `tests/skip_fe_test.cpp` covers COPS on/off and HEAT defaults/clamp 1..7/bad input;
  build `SpeedBreaker-boot.exe` hash above, `skip_fe_test` + `input_record_test` pass.
- **Open (user test pending)**: whether heat is taken from `mHeatLevel` (+0x20), from the
  ForceHeatLevel attribute (set for both here) or elsewhere; whether heat 7 spawns the
  supercharged Rhino SUVs in a quick race (racetable(6) is assumed present without the Black
  Edition flag `0x82A2CE06`); whether AIPursuit's quick-race 1..5 base/max clamp matters when
  the player's heat is 7. Test: `NFSMW_SKIPFE=1 NFSMW_SKIPFE_RACE=3.1.1 NFSMW_SKIPFE_COPS=1
  NFSMW_SKIPFE_HEAT=7`, check the `[skipfe] cops on...` log lines and whether cops spawn / what
  cars they drive; also try `NFSMW_SKIPFE_RACE=19.9.70` directly.

### Follow-up: heat 7 dropped to 5 (2026-12-24, after the first in-game test)

User test: the race starts at heat 7 and the first cop is a supercharged Rhino SUV, but the heat
immediately drops to 5 and later cops are the usual heat-5 corvettes. Cause (GC `AIPursuit.cpp`
OnAttached/OnTask, mirrored in the 360): `AIPursuit`'s constructor hard-wires the quick-race
branch (`kRaceContext_QuickRace && !IsChallengeRace`) to `mBaseHeat = 1.0`, `mMaximumHeat = 5.0`,
and `OnTask` does `heat = bClamp(heat, mBaseHeat, mMaximumHeat); iperp->SetHeat(heat);` — so the
player's heat 7 is clamped to 5 on the first update and `SetHeat(5)` picks `racetable(4)` (the
heat-5 corvettes). The first cop had already been picked from the initial heat-7 attrib
(`racetable(6)`), confirming heat 7 / the Rhino SUVs do work when the heat stays 7.

Fix: third hook `SB_HOOK(sub_82113A10)` (360 `AIPursuit::AIPursuit`, the only caller is the
AIPursuit Construct at `0x82114214`; `this` = r3 before the original runs). After the original,
with cops on: `*(float*)(pursuit + 0xE4) = heat` (`mBaseHeat`), and
`*(float*)(pursuit + 0xE8) = max(existing, heat)` (`mMaximumHeat`; quick race ctor wrote 5.0
there, so heat 1..5 keeps the normal 5.0 ceiling and 6/7 stay at 6/7). Offsets from the ctor:
0xE4 base, 0xE8 max, 0xEC scale (1.0 in the use-world-heat branch). Log: `[skipfe] AIPursuit
built: pursuit heat base N, maximum M (was W)`. PAL mapping: `sub_82113A10` -> `sub_82113A10`
in both PAL discs (reloc-equal). Rebuilt and installed `SpeedBreaker-boot.exe` SHA-256
`F2640FC4E4B7B5D64FD4189E304C684DD8ADE3EE0D5B3C73ED2733171B6A819D`; tests pass. Pending user
test: heat 7 should stay at 7 and following cops be the Rhino SUVs; heat 1..5 unchanged.

### Challenge 19.9.70 police AI modifiers (2026-12-24, after the heat-7 test)

User test: heat 7 now stays 7 and the cops are supercharged Rhino SUVs, but they are less
aggressive than in Black Edition challenge 19.9.70; heat 3 climbs normally but races end
before heat 4-5. Investigation of the event data (GAMEPLAY.BIN vault `race_bin_challenge`,
collection key `0x590A95A2`, `race_bin_challenge/challenge_35_collectors_edition`, parent
`0x77106534`-style challenge template) and the 360 image:

- **No AI skill/aggression/timer modifiers exist in the event.** Its gameplay attributes are:
  `CollectorsEditionRace=true`, `ChallengeSeriesRace=true`, `InitiallyUnlocked=true`,
  `ForceHeatLevel=7`, `MaxHeatLevel=7.0`, `ForceTrafficDensity=100`, `ChanceOfRain=0`,
  `PlayerCarType='CS_CAR_35'`, `LocalizationTag=70`, `Reputation=500000`,
  `ThreshholdValue=500000.0`, `Region='city'`, `gameplayvault='challenge_35_collectors_edition'`,
  `CopSpawnType='copsuvpatrol'`, `CopSpawnPoints=`empty (`0xEFFECADD`), `Children=`empty,
  `racestart=0xBD51ABB9` (startgrid1 in the event vault). Not set (class default): `PursuitRace`,
  `UseWorldHeat`, `CopsInRace`, `ScriptedCopsInRace`, `CopDensity`. No skill, reaction,
  aggression, spawn-timer or pursuit-level override. All the police AI tuning
  (`CollapseAggression`, `CollapseSpeed`, `TimeBetweenCopSpawn`, `TimeBetweenFirstFourSpawn`,
  `NumCopsToTriggerBackup`, `FullEngagementCopCount`, `ScaleEscalationPerBucket`, ...) comes
  from the `pursuitlevels` collection picked per heat by `AIPerpVehicle::SetHeat`
  (`pursuitescalation` `racetable(heat-1)` for racing a non-PursuitRace event), identical to
  our SkipFE race once base/max heat are forced to 7.
- **The one event-specific police modifier is `CopSpawnType`** (gameplay attr key `0xD686D61E`,
  text). Every Challenge Series pursuit carries its own cop vehicle type: `copghost` (19.8.5-
  9), `copgto` (19.8.10-15, 21-25, 29), `copgtoghost` (19.8.8, 16-20, 22), `copsporthench`
  (19.8.26-28, 30, 66-68), and `copsuvpatrol` **only for 19.9.70**. In the 360 image
  `GRaceStatus::StartRace` (`FUN_823633d8`) reads `CopSpawnType` (getter at `0x8235b5d0`,
  key materialised at `0x82363a94`) and, if non-empty, calls
  `FUN_82345248(_DAT_ffffffff82a2cb24, text)` at `0x82363ac8`. `0x82A2CB24` is the
  `AICopManager` singleton (its vtable at `0x82065CAC` holds `0x820EA958` ctor, `0x820EB6A8`
  VehicleSpawningEnabled, `0x820F18F8` ResetCopsForRestart). `FUN_82345248` is
  `AICopManager::GetAvailableCopVehicleByName`-equivalent: hashes the name, looks it up in the
  cop pool hash map at manager+0x8C (0x8234A370), and if absent creates
  `ISimable::CreateInstance("PVehicle", VehicleParams(AICopManager, DRIVER_COP=4,
  StringToKey(name), ...))` (0x820E52C8/0x820E1E38/0x8212BFB8), QueryInterface + vtable+0x84,
  and inserts it in the map (0x82349E18). It does **not** activate or spawn the car — it only
  pre-creates an inactive `copsuvpatrol` PVehicle in the cop pool at race start. Right before
  that, `0x82363A70` calls `FUN_823451A8` -> `FUN_82344FE0`, which walks the race's `Children`
  (attr `0x916E0E78`) and spawns cop types from each child (attrs `0xF833C06F` text /
  `0x9652AF0F` bool) — empty for 19.9.70. `FUN_82345468` clears the pool (called from
  StartRace `0x8236340C` and ResetCopsForRestart `0x8233E594`).
- **Generic challenge-only branches on `GRaceStatus::IsChallengeRace()` (`0x820E5E58`)** (not
  event-specific, but they differ between the challenge and our quick race):
  `AICopManager::ResetCopsForRestart` (`FUN_820F18F8`, matched to GC AICopManager.cpp:2150)
  sets `mLockoutTimer = 60.0` (`0x82057114`) normally but `0.0` (`0x82061CE8`) for challenge
  races; `AIPursuit::OnTask` escalation bucket is capped at 14 for challenges (`0x82117BD0`);
  `AIPursuit` ctor (`0x82113E1C`) / `GetUseWorldHeatInRace` not taken for 19.9.70
  (`UseWorldHeat` not set); `AICopManager::CommitPursuitDetails` is skipped for challenges
  (career stats only). Call sites `0x82106D8C/0x82106E0C` are career stat bonuses only.
- `CopSpawnType` has no other reader in the 360 image (key only materialised at 0x8235B5F0
  accessor and 0x82363A94 StartRace).
- Localised cop names (ENGLISH.BIN): `copsuv`/`copsuvpatrol` = "SUV Heavy", `copsuvl` =
  "SUV Light", `copsporthench` = "Federal Pursuit Vehicle", `copgto` = "State Pursuit
  Vehicle", `copgtoghost` = "State Undercover Vehicle", `copsportghost` = "Federal Undercover
  Vehicle", `copghost` = "Civic Undercover Cruiser", `copmidsize` = "Civic Cruiser",
  `copcross`/`copsport` = "Cross".
- **Not yet proven** what makes the SUVs feel more aggressive in 19.9.70. No event AI modifier
  exists; candidates: the `copsuvpatrol` pool preload at StartRace (the SUV is available
  immediately / can be picked by the by-class spawn path), and the challenge-only
  ResetCopsForRestart lockout=0 (no 60 s cop lockout after a reset) — the latter is worth
  testing next. The `ATTRIBUTES.BIN` attrib db (`GLOBAL\ATTRIBUTES.BIN`, db vault: .bin StrE
  strings + .vlt DepN/StrN/DatN/ExpN/PtrN; ExpN records `(key, cls, 0, dlen, doff)` with doff
  relative to DatN at vltoff+64) holds the `pursuitescalation` racetable/heattable collections
  and the `pursuitlevels` cop lists, not yet parsed.

### Hooking the end of a race (2026-12-24)

The 360 `GRaceStatus` exposes its race-lifecycle methods to the FEng script language: a
registration table in `GRaceStatus::Init` (in the big script-bind function around
`0x8235E290`/`0x8237B2F8`, pairs of (name string at `0x8208xxxx`, wrapper function at
`0x8236xxxx`)) gives the names: `InitRacers`=`sub_823633D8` (the function we call the SkipFE
hook target; it preloads `CopSpawnType`, builds racer info — it is *not* `StartRace`),
`StartRace`=`0x82365788`, `NotifyRaceFinished`=`sub_82364630`, `NotifyRacePlacement`=
`sub_823655C0`, `EnterPostRaceFlow`=`0x82365D08`, `AbandonRace`=`0x82365B80`,
`ShowRaceOverSummary`=`sub_82366170`, `ShowWinningPostRaceScreen`=`0x82367AE0`,
`ShowLosingPostRaceScreen`=`0x82367AD8`, `IsRaceCompleted`=`0x82366810`,
`AllHumanPlayersDone`=`sub_82366910`, `ResetCopsForRestart`=`0x82366F20`. Script wrappers are
invoked through the guest function table, so `SB_HOOK(sub_...)` catches them when the game's
scripts call them (no direct `bl` callers).

- **`sub_82364630` = `NotifyRaceFinished`** (in `ppc/ppc_recomp.88.cpp`, mapped in
  `ppc_func_mapping.cpp`): the per-racer "race finished" script command. `r3` = racer handle
  (0 → resolves to the player's simable via global `0x82C74BA0`); calls `GetRacerIndex`
  (`sub_82364C70`, 1-based) → `GRacerInfo* = *(0x82A2CB18) + 0x20 + (index-1)*0x1A0`; calls
  `sub_82335150` (marks the racer finished, writes the finish time), sets
  `GRacerInfo+0x18 = 1.0f`, `sub_8232E8C8(GRaceStatus)`, and for human racers runs the race-over
  notification/placement flow (calls `0x824D6260` = race placement notify, `0x8233A430`,
  `0x82337198`, `0x82337760`, ...). This is the earliest per-racer "crossed the line" hook;
  filter `GetRacerIndex(r3) == 1` for the player (or racer `index 0`).
- **`sub_82335150` = `GRacerInfo::FinishRace`**: lowest-level finish stamp. `r3` =
  `GRacerInfo*` directly; sets `*(u8*)(r3+0x21)=1` (finished flag) and finalises the timer at
  `r3+0x14C`. Called from `NotifyRaceFinished` (`0x823646A8`), from `0x82335854` (GRaceStatus
  internal update path — e.g. non-human/timeout finishes) and `0x824D21F0`.
- **`EnterPostRaceFlow` (`0x82365D08`)**: called by the FE/race-over flow (not by C++ `bl`,
  hence not in `ppc/`): calls `0x82333618(GRaceStatus)` (in `ppc/`, called also from
  `0x82367B20`/`0x823681D0`), `AbandonRace` (`0x82365B80`), and either the career branch or
  `ShowWinningPostRaceScreen`/`ShowLosingPostRaceScreen` (`0x82367AE8`).
- `ShowRaceOverSummary` (`sub_82366170`, in `ppc/`) queues a deferred 0x10-byte node
  (callback `0x82086320`) on the `0x82A2CB50` list when `*(u32*)(0x82A2D274)==1`.
- **Recommended hook for "the moment a race ends":** `SB_HOOK(sub_82364630)` (player finish,
  racer index from `sub_82364C70(ctx.r3)`), or `SB_HOOK(sub_82335150)` if every finish source
  (including `0x82335854`) is wanted. Both exist in generated `ppc/`; adding the hook needs
  PAL name-table regeneration (`survey/region_map.py table`) like the other hooks. No code
  changed yet for this — the investigation only named the hook points.

### NFSMW_BENCHMARK_MODE: quit when the player finishes (2026-12-24)

Implemented the race-end hook as `NFSMW_BENCHMARK_MODE` (non-empty and != "0"; only read inside
`game::skip_fe::FromEnvironment()` after the `NFSMW_SKIPFE` early return, so it only works with
SkipFE on). `Launch::benchmarkMode` in `runtime/game/skip_fe.h`; `AfterRacerFinished(base,
racerInfo)` in `skip_fe.cpp` and `SB_HOOK(sub_82335150)` (GRacerInfo::FinishRace, r3 =
GRacerInfo*, saved before the original runs). The player's racer is `GRaceStatus::fObj
(0x82A2CB18) + 0x20` (`kRaceStatus`, `kPlayerRacerInfo`); other racers (AI) are ignored. On the
player's finish it logs `[skipfe] NFSMW_BENCHMARK_MODE: the player finished the race, quitting`
once and calls `quitsignals::Request()` (`runtime/platform/quit_signals.h`: new
`kRuntimeRequest = 0x7FFF0001` + `Request()`, first request wins; `Name()` returns
"benchmark mode (race finished)"). That is the same clean path as the window close button:
`video::RunFrame` sees `quitsignals::Requested()`, main saves settings, shuts down the renderer,
video, clears the crash marker, flushes the log and `_Exit(0)`. Works headless too (main's
NFSMW_HEADLESS wait loop checks `quitsignals::Requested()`).

Files: `skip_fe.h/.cpp`, `platform/quit_signals.h`, `tests/skip_fe_test.cpp` (ClearEnv +
benchmark mode on/off/0/empty/enabled-only-with-SkipFE checks), `docs/TESTING.md` bullet.
PAL tables regenerated (`pal_es_names.h` / `pal_de_names.h`: `sub_82335150` -> PAL
`sub_82335128`; `0x82A2CB18` -> same in PAL). Built (windows-clang), `skip_fe_test` and
`input_record_test` pass, installed `SpeedBreaker-boot.exe` SHA-256
`96E166B3F5CFF4657F7CD109CF364337E717E59109307E31EACF9D269A0B82CF`.

**5 s delay (2026-12-24, after the first in-game test):** the quit fired the instant the player
crossed the finish line, before the race over screen was seen. `AfterRacerFinished` now logs
`... the player finished the race, quitting in 5 s` and spawns a detached host thread that
sleeps 5 s (`kBenchmarkExitDelaySeconds = 5` in skip_fe.cpp; `<chrono>`, `<thread>`), logs
`... 5 s after the finish, quitting` and then calls `quitsignals::Request()` as before. The hook
returns immediately, so the guest keeps running (simulation, race over UI) during the wait.
`skip_fe_test` unchanged (delay is not env-driven). Rebuilt/installed `SpeedBreaker-boot.exe`
SHA-256 `0BEE9A6AFC9AF6F659A57681595385A7692BB72EEAC6C1572185C50D61184C74`. Pending user test:
the race should run ~5 s past the finish line before the clean exit (`window closed`).

### NFSMW_BENCHMARK_MODE: game-over conditions other than the finish line (2026-12-25)

User test finding: in races with cops a player arrest (busted) never reaches `FinishRace`, so
benchmark mode kept running; a blown engine / totalled car in a Drag race should also count as
race over. Investigated the 360 recompiled `ppc/` and implemented.

`GRacerInfo`'s game-over flags are the consecutive bytes at `GRacerInfo + 0x1C..0x21` (same
layout as the GC reference; verified in `ppc/ppc_recomp.81.cpp`), each written by its own
`GRacerInfo` method that takes `GRacerInfo*` in r3, returns early if `+0x21` (finished) is
already set, sets its byte to 1 and updates the racer's timers (`+0x14C`...):
- `+0x1C` mKnockedOut — `sub_82333DD0` `GRacerInfo::KnockOut()`; only caller is the race script
  wrapper `sub_82363C00` ("KnockoutRacer"/"TotalRacer").
- `+0x1D` mTotalled — `sub_82333E90` `GRacerInfo::TotalVehicle()`; callers: script wrapper
  `sub_82363CE8`, the vehicle-total handler `sub_82398250` (thunk `sub_823981F0`), script
  dispatcher `sub_824D2150` (state code 9).
- `+0x1E` mEngineBlown — `sub_82334120` `GRacerInfo::BlowEngine()`; caller: the engine-blown
  handler `sub_82385CA0` (thunk `sub_82385C40`).
- `+0x1F` mBusted — `sub_82333F50` `GRacerInfo::Busted()`; only caller is `AIPursuit::OnTask`
  (`sub_82117950`) on its AI-racer branch (~0x82118834: `Busted`, `sub_823340B0` ForceStop,
  `UCrc32("AIRacerBusted")` @0x82064A44 → `sub_820E1E38`).
- `+0x20` mChallengeComplete — `sub_82334010` (not used by benchmark mode).
- `+0x21` mFinishedRacing — `sub_82335150` `GRacerInfo::FinishRace()` (the existing hook).

These six setters are the only writes to those bytes in the recompiled code.

**Player busted does not call `GRacerInfo::Busted`.** In `AIPursuit::OnTask` (`sub_82117950`,
this = r31 = r3; `ppc_recomp.6.cpp` lines ~23957..27106) the player branch only posts
`MPerpBusted` (kind gameplay) and sets `AIPursuit::mIsPerpBusted` at **+0x114** (same offset as
the GC reference; stores at ~lines 26603 and 26997), plus `mPursuitStatus` **+0x128** = 3
(`PS_BUSTED`, line 25960). `GRacerInfo::Busted` + ForceStop are only for AI racers. So the
player-arrest hook is the `sub_82117950` hook watching `mIsPerpBusted`.

Implementation (`runtime/game/skip_fe.{h,cpp}`):
- anonymous-namespace `IsPlayerRacerInfo(base, racerInfo)` and `ScheduleBenchmarkExit(reason)`:
  SkipFE + benchmark-mode gated, atomic once, logs
  `[skipfe] NFSMW_BENCHMARK_MODE: the player's race is over (%s), quitting in 5 s`, detached
  thread sleeps 5 s, logs `[skipfe] NFSMW_BENCHMARK_MODE: 5 s after the race ended, quitting`,
  `quitsignals::Request()`.
- `AfterRacerFinished` (existing `SB_HOOK(sub_82335150)`) → reason `finished`.
- `AfterPlayerRacerOut(base, racerInfo, reason)` from new hooks `SB_HOOK(sub_82333DD0)` "knocked
  out", `SB_HOOK(sub_82333E90)` "car totalled", `SB_HOOK(sub_82334120)` "engine blown",
  `SB_HOOK(sub_82333F50)` "busted"; r3 saved before the original, player GRacerInfo equality
  checked like FinishRace (AI racers ignored).
- `AfterPursuitTask(base, pursuit)` from `SB_HOOK(sub_82117950)`: reason `busted` once
  `PPC_LOAD_U8(pursuit + 0x114)` (`kPursuitPerpBusted`) is non-zero. OnTask is the per-tick
  pursuit step, so the check runs every tick after the original until it fires.
- `kRaceStatus`/`kPlayerRacerInfo`/`kPursuitPerpBusted` constants and comments in `skip_fe.h`.
- PAL tables regenerated (`survey/region_map.py table` ES + DE): `sub_82117950` same address,
  `sub_82333DD0`→`sub_82333DA8`, `sub_82333E90`→`sub_82333E68`, `sub_82333F50`→`sub_82333F28`,
  `sub_82334120`→`sub_823340F8` (same deltas in DE); 193 addresses, 84 hooked functions; both
  `tests/region_addresses_check.py` runs pass. The four flag setters are outside `.pdata`,
  mapped by neighbour delta -0x28, bytes compared exact.
- Built (windows-clang, `skip_fe_test` + `input_record_test` pass), installed
  `SpeedBreaker-boot.exe` SHA-256
  `30C0B9894CC2300552488CD4A785B322D7F10ABBBC0DD93C55CB324CF9EE4FDF`. `docs/TESTING.md` bullet
  updated. **Not committed / not pushed** (user asked to hold).

Pending user test: cops race where the player is busted → log
`... the player's race is over (busted), quitting in 5 s` then clean exit ~5 s after the busted
screen; Drag race with a blown engine / totalled car → `(engine blown)` / `(car totalled)`;
normal finish still logs `(finished)`.
