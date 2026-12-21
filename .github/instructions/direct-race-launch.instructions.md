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
  logs `[skipfe] direct race launch on: race "...", track N, L laps, K AI cars, player car "..."`.
- Environment variables: `NFSMW_SKIPFE=1` turns it on (unset or `0`: nothing is written);
  `NFSMW_SKIPFE_TRACK` (SkipFETrackNumber), `NFSMW_SKIPFE_LAPS` (SkipFENumLaps),
  `NFSMW_SKIPFE_AI` (SkipFENumAICars) are decimal integers; `NFSMW_SKIPFE_CAR` a car key (cut to
  63 characters); `NFSMW_SKIPFE_RACE` the race id (cut to 15 characters; empty: free roam);
  `NFSMW_SKIPFE_SEED` the fixed `bRandom` seed, decimal or `0x` hex (default `0x12345678`).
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
  framerate dip / Frame Rate 30) pending.** Open: which id is a given Quick Race track
  (e.g. the benchmark's Rockridge & Union sprint), what `NFSMW_SKIPFE_TRACK` does once a race is
  built, whether a recorded drive plus the fixed seed makes runs repeat exactly (if behaviour
  still varies, look for another clock-seeded source: SimRandom is constants-only, see above), and
  whether playback lines up across runs (it depends on the same worlds loading in the same order
  and the same world-step counts; frame pacing is handled by the step-driven injection above).
