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

## Pixel shader diagnostics

To identify a draw's pixel shader, launch with `NFSMW_LOG_DRAWS=<seconds>`:
the log records one frame's draws, pixel-shader hashes and sampled texture
addresses. To skip every draw using a particular pixel shader, relaunch with
`NFSMW_SKIP_PS=<hex-hash>` (the hash after `ps_` in a `[draws]` line). This is
a diagnostic override; a shader shared by multiple effects will be skipped
in all of them.

The Motion Blur setting (Settings > Graphics, `NFSMW_MOTION_BLUR=off` for one
run) switches off the full-screen filter pass `ps_d52a5eb6c17f9598`'s blur: it
forces that shader's per-pixel blend weight to 0 (dropping the
neighbouring-tap contribution) while the rest of the draw, which also
composites the scene, still runs. The shaders it can alter are the
`kShaderOverrides` table in `runtime/gpu/renderer.cpp`, matched by the hash of
the shader's microcode; an entry logs a message and leaves the shader as is if
its expected GLSL statement isn't found. `NFSMW_LOG_PS_CONSTS=<hex-hash>`
logs that shader's used constants every 15th frame, with the fastest car's
speed (`NFSMW_LOG_C5=1` logs the command-processor writes carrying a nonzero
blur strength; `NFSMW_DUMP_GUEST=<hex-addr>[,<words>]` dumps guest memory
beside it; `NFSMW_TRACE_GUEST_ADDR=<hex-addr>[,<hex-bytes>]` logs the host
code that writes a guest range, on Windows).

F9 cycles the motion vector view (off; the vectors over the whole picture; split,
the picture on the left half and the vectors on the right, a black line between,
to watch the blur and the vectors together): the same pass draws the camera's motion
vectors in place of the picture (Middlebury colour wheel: hue is the
direction, saturation the length, full at 24 pixels; white is still). The
vectors come from the depth buffer (the pass's `t2d_4`, read as z/w),
reprojected with the previous picture's view-projection
(`runtime/gpu/motion_vectors.h`; the matrices are read in the view setup hook
in `game/hfr.cpp`, the player's view id 1). A camera cut shows no motion.
Switching it on compiles shader variants (one hitch). Vehicles show their own
motion, exactly over their silhouette: while the view is on, every draw into
the scene's targets (colour base 0, pitch 1280) also attaches a host-only
RGBA16F velocity target as colour 3 (cleared each picture, so a pass does not
split), and a vehicle's own opaque draws write it through a pixel shader
variant: the fragment's NDC (from `gl_FragCoord`) and depth are reprojected
through the vehicle's previous matrix (world-before * view-projection-before,
matched across pictures by render object), as the camera's are through the
previous view-projection. A vehicle's draw is recognised by its vertex shader's
c0-c3 holding the vehicle's world * view-projection as columns, and must write
depth (the translucent shadow blob under a car uses the same matrices). The
blur pass reads the target (binding 31) over the camera's vector. Objects not
yet placed (a zero position) are skipped. Rigid motion only: wheels' rotation
is not seen.

Motion Blur: Per-object (Settings > Graphics, `NFSMW_MOTION_BLUR=per_object`;
experimental) uses the same vectors without F9: the same blur pass
(`ps_d52a5eb6c17f9598`) has its own blend of eight fixed taps replaced by a
blur sampled along each pixel's motion (the camera's from the depth; with
`NFSMW_MV_VEHICLES=0` (or F10) turns off the vehicle's, which a vehicle's draw wrote, on
by default (off, the scenery's blur can be judged alone). The strongest explicitly written
object motion within 14 pixels can take over a farther pixel's (so a fast
vehicle's blur covers the edge of its silhouette). Camera-only scenery vectors
cannot spread to neighboring geometry; samples nearer than the pixel are not blurred into
it, the length is capped, and the sample positions are jittered per pixel.
Short/Long shutter uses 0.4/0.8 motion frames, boosted to 0.6/1.2 with engaged
nitrous. The experimental `NFSMW_MV_BLUR_SHUTTER=<0.05-2>` overrides the normal
shutter in either setting; engaged nitrous multiplies it by 1.5.
`NFSMW_MV_BLUR_MAX=<2-200>` (default 40, the longest blur in
pixels of the 1280x720 picture) and `NFSMW_MV_BLUR_KNEE=<0-60>` (default 6: an
object's own motion under that many pixels is not blurred, ramping in up to 2.3
times as many; the camera's motion has no such floor) set it. The game's own radial blur is not
applied in this mode. `NFSMW_DUMP_GLSL=<hex hash>` writes a pixel shader's
translated GLSL to `ps_<hash>.glsl`.

The GPS directional arrow is excluded by its named model's exact index-buffer
spans, not by shader or proximity. Its visible pixels get neither camera nor
object blur, and cannot borrow nearby vehicles' motion. F9 shows those pixels
as stationary, including with F10 vehicle vectors disabled. `NFSMW_LOG_MV=1`
prints `[mvgps]` once when the model is found and once when its draw is excluded.

Vehicle vectors require positive vehicle-buffer ownership; proximity to a car's
bounds never grants ownership. The bounds fallback and its setting are removed.
The old config key `motion_blur_vehicle_bounds` and environment override
`NFSMW_MV_BOUNDS_FALLBACK` no longer enable it. Generic/prop matching cannot
bypass this requirement either. Unowned draws retain camera-motion fallback.
The buffer allocation ranges remain estimated, and blur-pass neighbor borrowing
is unchanged. `NFSMW_MV_OWNERSHIP=0` therefore disables all vehicle vectors.

Per-object mode and the vector view now use deterministic rigid smackable
vectors by default (`NFSMW_MV_SMACKABLES=0` disables them for comparison).
The connection's creation generation, hierarchy node, mesh and view identify a
part, not its proximity to a car or another copy of the same mesh. Sorted
playback brackets its exact index span with tagged PM4 NOP packets containing
the queued world transform. Begin/end packets carry ownership through command
buffer flushes and indirect buffers; swaps also clear ownership. The metadata
writer follows the native D3D flush trigger at device+8, which leaves 160 bytes
of packet headroom before the command limit at device+4. It checks that actual
limit instead of requiring an early flush to move the trigger.
Motion uses the actual clip transforms from consecutive rendered pictures. Address reuse,
missing history, camera cuts, ambiguous transforms and skinned draws cannot
borrow another object's history. Stationary props retain the camera-only path
instead of introducing new neighbor-spread sources. F10 still controls only
vehicle vectors, independently of smackables.

With `NFSMW_LOG_MV=1`, `[smackgpu]` reports tags received by the command processor,
owned scene draws, moving/stationary draws and rejected history every 60 pictures.
Test a collision with several identical props and inspect their vectors with
F9. Confirm stationary props and nearby scenery remain stable, and compare with
`NFSMW_MV_SMACKABLES=0`. The Windows USA build is validated by regression tests;
live gameplay validation is still required. PAL Spanish/German address and
function-name mappings for these experimental hooks are still missing; their
region address/parity checks fail until those mappings are verified.

For additional smackable investigation, `NFSMW_FIND_SMACKABLES=1` plus F11
dumps the actual Xbox `SmackableRenderConn` list (`[smack]`), not a heap scan.
For 120 pictures, `[smackdraw]` follows each persistent WorldModel through its
allocated frame matrix into the sorted mesh draw (up to 200 lines per window). Shared
meshes are distinguished by their actual queued matrix pointers, with no
distance or approximate-transform matching. The trace option is not required
for vectors, and tracing can continue with vectors disabled.
The same option also logs connection creation, model attachment and
destruction as `[smacklife]` (up to 128 events). Each creation gets a new `id`,
so reusing either a connection or WorldModel address does not reuse its identity.
Model attachment automatically starts a window when none is active (up to three
windows); F11 rearms that budget. This includes rendering after the attachment
picture, even if an earlier F11 snapshot found an empty list. `[smackroot]`
records up to 32 owners entering WorldModel rendering. At each window's end,
`[smacktrace]` summarizes root rendering, model rendering, queuing and sorted
playback, including the number of owner matches at each stage.

Motion vector diagnostics (all log to stderr, `NFSMW_LOG_MV=1`):
Pause signaling, picture pause diagnostics and blur holding are enabled only in
**Per-object** mode. In Original/Off the guest hooks call their originals without
reading pause counters or updating signals; no pause lookups or hold checks run
in the renderer. F9 can still show live vectors in those modes, without freezing.
Mode changes discard held data and reset the signal at the next renderer
settings boundary. Enabling Per-object while already in a menu does not invent a
pause event: resume driving and open the menu again to test holding.

`[mvpause] begin/end` records explicit guest frontend-menu pause signals. Begin
is sent only when the shared Xbox `QueuePackagePush`/`QueuePackageSwitch` paths
actually add a frontend pause request. This covers the pause menu, D-pad map,
reputation/SMS screens, contextual results and event-entry dialogs, and other
screens using these paths. Suppressed/out-of-game operations and operations
that leave the request count unchanged cannot start it; standalone loading/error
pause requests cannot start it either.
End is sent when frontend release/reset handlers remove the last request, so
nested menus do not resume it early. Check Start/Back/Resume, Options/Tuning and
back, D-pad Left/Down/Right open/back, contextual Up results/event dialogs,
restart, quit, and a controller-disconnect overlay while paused. Accepting an
event or entering a location can change scenes rather than just resume; the
signal does not imply the old scene remains valid for blur preservation. The
`guest pictures` value is the swap count when the event is handled, **not** a
GPU-picture tag. Each transition also has an `event` number.

`[mvpausepic] picture P paused S event E` records the state latched on a
picture's first player-view setup. Repeated setups keep that state, even if a
newer frontend event has arrived. `[mvpausegpu]` reports it when the command
processor reaches that same picture's swap; `[mvb]` includes it at the blur
draw. Match picture/event numbers, not log-line order or a fixed CPU/GPU lag.
`record 0 paused -1` means the exact picture record is missing or overwritten,
not an unpause signal. Pause metadata shares the existing 16-picture motion
history; a long pause continues publishing its state on every new picture.
`[mvhold] picture P hold 1 source Q ... reason begin` retains the last adjacent
unpaused picture's object-velocity image and matching camera/nitrous constants.
The Per-object `[mvb]` suffix reports `hold`, `source`, `velocity-picture` and
the selected `nitrous` state; held source and velocity-picture must agree.
The image stays in place: paused scene draws skip the velocity attachment and
matching work, with no velocity clears, extra image, copy, pass or wait added.
This is blur-only presentation state, not current-picture temporal motion.
While held, F9 shows that same field. F10 changes invalidate it on the next
picture; shutter-length changes still apply, using the retained nitrous state.

`hold 0` records resume or invalidation. Missing picture metadata, picture/event
gaps, camera cuts (including cumulative view changes across a hold), render-scale
or blur-mode changes discard the snapshot. A raw motion-vector consumer disables
holding so its vectors remain current. Unavailable holds use the existing live
vector path; they never resurrect an older nonzero field mid-pause.

Test a moving car and camera, stationary pauses (must remain zero motion), and
pausing during nitrous then releasing its button. Hold a pause longer than the
16-picture ring and check that `source Q` stays unchanged, with zero velocity
clears/writes during the hold. Resume must clear/rebuild vectors for the current
picture without a streak. Repeat at 30 fps and with HFR, and exercise the menu
paths above, scene changes, resolution changes, F9/F10, and Per-object -> Off ->
Original -> Per-object. Original/Off must retain their normal blur behavior and
emit no new pause/hold records. Compare `[motion-profile-*]` CPU/GPU timings with
the preceding diagnostic build, without GPU readback probes. Structural cost is
one small motion snapshot lookup per Per-object scene picture plus cached checks
per draw; runtime overhead and visual alignment still require in-game validation.
Only the USA Windows build has been validated; the experimental PAL hook
address tables still need regeneration from the corresponding disc surveys.

`NFSMW_LOG_OFFSETS=1` (`[mvl]` the vehicle list, `[mvy]` how many draws of a car
hold its matrix exactly, `[mvu]` draws near a car that its path did not take),
`NFSMW_LOG_JUMPS=1` (`[mvj]` parts whose movement changed visibly from the
picture before), `NFSMW_LOG_LIGHTS=1` (`[mvz]` draws at a car that write no
depth). `NFSMW_MV_NO_LOCAL=1` turns the per-part vehicle matching off,
`NFSMW_MV_NO_MARKER=1` the "not written" marker draws, `NFSMW_MV_NO_SMOOTH=1` (and
`NFSMW_MV_SMOOTH_PICTURES=<1-6>`, default 6) turns off the smoothing of the camera's step over the last few
pictures (the camera's picture-to-picture step varies by about 50% at the 90th percentile; the average
of six varies by 11%), `NFSMW_MV_STATIC_WRITE=1` writes the camera's
vector for static draws, and `NFSMW_MV_WHEEL_SPIN=1` the experimental wheel
rotation.
F11 logs a marker (`[mark] #n frame F guest pictures P`) with a short toast, to
note the moment something looked wrong; the frame is the renderer's, the same as
the `[mv...]` lines'. F10 toggles the vehicles' own motion vectors (a toast says whether they are enabled
or disabled; they are on by default, `NFSMW_MV_VEHICLES=0` starts with them off). Off, every pixel, the
cars' too, has the camera's motion from the depth. Only the game's listed cars are
followed, and only draws of the vertex shaders `f3cb08fa`, `31a7fc62` and `50eb5376`
can give a vehicle's vector (`NFSMW_MV_VEHICLE_VS=<hex>[,<hex>...]` adds shaders);
the matching of a draw to a car by anything else (`NFSMW_MV_GENERIC=1`) took trees
and props for moving things. `NFSMW_LOG_CAR_OBJECT=1` logs each vehicle object's floats
once (`[carobj]`) to find its fields.

`NFSMW_LOG_CAR_DRAWS=1` logs, once per vertex shader and constant slot, where
a vehicle's world matrix, its world-view-projection, the view-projection or a
vehicle's position sits in the vertex shader constants (`[cardraw]` lines; the
vehicles' matrices come from the render list read at the view setup, per
picture). It is the first step of per-vehicle motion vectors.

## Motion blur integration

Check Graphics > Motion Blur in Original, Off and Per-object modes after a
renderer update. Change Internal Resolution, Shadow Edges, Sharper UI and Movie
Upscaling without changing the blur mode: their shader variants must coexist.
The motion variants keep their velocity texture and sample count while other
variants compile. `shader_patch_test` covers blur statement replacement with
both array registers and the AMD driver workaround's scalar registers.

With Per-object blur selected, change Graphics > Shutter Speed between Short
and Long while driving. It applies live without changing blur mode or requiring
a restart, and is ignored by Original and Off. Short is the default.
Switch Internal Resolution, Shadow Edges and Sharper UI with
each shutter selected; their fallback pipelines must retain the shutter choice.
With Original or Off selected, Shutter Speed must be greyed out: neither the
controller/keyboard nor the mouse arrows may change it. The row stays focusable
to explain why it is unavailable. Select Long, switch to Original and back to
Per-object, and verify Long is retained and editable again. A
`NFSMW_MOTION_BLUR` override must determine availability rather than the stored
menu choice.

The shutter is frame-relative, not a fixed exposure time:

| Shutter Speed | Frame fraction | At 60 fps | At 30 fps |
|---|---:|---:|---:|
| Short (suited to 60 fps) | 0.4 | 6.67 ms (1/150 s) | 13.33 ms (1/75 s) |
| Long (suited to 30 fps) | 0.8 | 13.33 ms (1/75 s) | 26.67 ms (1/37.5 s) |

While the camera's followed car has nitrous engaged, Short rises to 0.6 frames
and Long to 1.2 frames. At 60 fps those are 10/20 ms; at 30 fps, 20/40 ms.
This follows the game's engaged-nitrous state, not the button alone. Verify
both settings while starting/stopping nitrous and holding the button with an
empty tank: the stronger blur must end when nitrous disengages. Opponents'
nitrous must not strengthen the player's blur. No followed car means no boost.
The state travels with each motion picture, not the guest's newest input.

Times assume that many distinct motion pictures per second, not repeated
presentation frames; motion suppression, caps and depth rejection can shorten
the effective blur.

The setting is saved as `video.motion_blur_shutter = "short"` or `"long"`.
Override it for a run with `NFSMW_MOTION_BLUR_SHUTTER=short` or `long`. Long
can increase blur tap counts up to the existing 16-tap limit and cost more GPU
time; motion suppression and the pre-shutter 40-pixel cap remain unchanged.
Keep the same shutter setting throughout each profiling run.

On AMD/Mesa, check Per-object blur in motion with anisotropic filtering at 16x:
shadowed building surfaces and car silhouettes must not gain thin bright seams
or outlines. Compare against Original blur. The per-object colour taps use
explicit LOD sampling to avoid divergent implicit derivatives; scene/shadow
sampler settings and blur tap counts remain unchanged.

After motion-vector optimizations, check car silhouettes, wheels and nearby
scenery with both shutter settings and nitrous, including camera cuts and
30/60 fps changes. Neighbour dilation reuses each velocity texel and only
evaluates object motion; its depth samples stay outside object-dependent
branches. Vehicle matching shares a serial-keyed picture snapshot per draw,
with vehicle inverses cached per publication. `motion_camera_test` checks
reprojection and ownership after repeated publication, singular-matrix recovery
and snapshot-ring overwrite. Re-run the same profiling race to measure gains;
a successful build does not establish a performance improvement.

### Measuring motion blur cost

For passive profiling, launch with `NFSMW_MOTION_BLUR_PROFILE=1` (Steam launch
options: `NFSMW_MOTION_BLUR_PROFILE=1 %command%`). This does not change the blur
setting. It enables renderer and presenter GPU timestamps automatically, even
if `NFSMW_GPU_TIMING=0` was set. Leave profiling off for ordinary play: it adds
CPU clocks/counters and GPU timestamp commands, but no extra waits, barriers,
submissions, readbacks, or motion-vector generation.

Use the same build, resolution, display mode, frame-rate cap and race for
Original and Per-object runs, with profiling enabled in both. Warm the shader
cache in both modes first, repeat each run, and avoid changing settings during
the measured race. Keep Smooth Motion off for a simple 60-frame comparison.
The startup lines explicitly say whether GPU timestamps are available.

- `[motion-profile-cpu]` labels each 120-swap frame range and records exact
  nanosecond totals, not the rounded milliseconds in `[perf]`: command-processor
  busy time and its actual thread CPU time, plus host-wall timings/call counts
  for camera/vehicle capture, vector matching/attachment setup, and recording
  the combined blur draw. Capture runs on a game thread; the other phases run
  on the command processor. Phase timings can include preemption, locks and
  driver calls; they are not thread CPU times and must not be summed with the
  command-processor totals. The first thread-CPU window is a baseline
  (`thread_valid=false`); discard it.
- `[motion-profile-gpu]` labels the **completed** matching frame range, counting
  frames only after their present submission retires. `renderer_ns` measures
  timestamp-covered renderer submission intervals, removing overlap between
  consecutive intervals; it is not completion-thread wake-up latency. Presenter
  post-processing is separate, in `[perf]`. `combined_draw_span_ns` times the
  entire motion-blur/bloom/combine draw in both modes, not just its blur math.
  These timestamp spans include pipeline overlap/dependencies: they are not
  isolated shader instruction costs and must not be added to `renderer_ns`.
- `mode_mask` is Original=1, Off=2, Per-object=4; multiple bits mean settings
  changed within that window. Discard mixed windows. GPU logs may arrive after
  the CPU line; join by the frame range, not their position in the file.
- `[motion-profile-presenter]` reports raw post-processing/AA GPU nanoseconds
  over 120 attempted presenter samples, with successful counts and failures.
  These windows are separate from guest-swap windows: the presenter can reuse
  a picture without post-processing it again. Normalize by its own `samples`,
  do not join it to a renderer frame range or add the two per-frame averages.
- Normalize totals by `count` to compare per-frame cost. Compare recorded draw
  counts, vector-attachment draws, moving/marker draws, and call counts too.
  Reject warm-up windows with `pipeline_skipped_draws`, and GPU measurements
  whose `valid` or `frame_valid` flag is false. Query overflow/failures and
  timed/total sample counts are explicit; an unavailable measurement is not a
  zero-cost result.

Vector writes share scene draws' colour attachments. Their **incremental** GPU
cost is therefore the difference between comparable Original and Per-object
runs, not a separately timed vector pass. Profiling overhead is present in these
runs; small differences need repetition rather than treating one run as exact.
The windows count guest swaps (including HFR in-between pictures), not world
simulation steps. The final unfinished window is not included.
Timestamp overlap accounting assumes intervals and gaps are shorter than half
the queue's timestamp range (its valid bits and period are logged at startup).

## Reusing motion vectors

Include `gpu/motion_vector_frame.h` for the renderer's borrowed raw-motion API.
On the command-processor thread, call `gpu::renderer::SetMotionVectorsRequired(true)`
before the pictures your effect needs, independently of the Motion Blur setting.
Call it with `false` when that consumer no longer needs generation; blur and the
experimental vector view retain their own demand. This is one global consumer
flag, not a per-caller reference count.

At your consuming pass, after the scene draws have been recorded, query
`gpu::renderer::GetMotionVectorFrame(frame)`. A failed query clears the output:
the picture's camera or object texture is absent, or generation was just enabled
and needs the next picture. Success describes work recorded so far, not a promise
that the scene is complete. There is no automatic consumer callback.

- `picture` identifies the guest picture, not an independently presented HFR
  interpolation. `cameraSerial` distinguishes camera updates within a picture.
  Reset your history on camera cuts, picture gaps and resolution changes.
- `cameraReprojection` is raw, row-major current-clip-to-previous-clip
  reprojection, using row vectors and guest depth (`z/w`). Divide by the resulting
  `w`; UV displacement is `(previousNdc.xy - currentNdc.xy) * vec2(0.5, -0.5)`.
- `objectImage`/`objectView` are the existing RG16F object overrides, including
  camera motion, not a dense scene-motion image. An object's RG is previous UV
  minus current UV. X below 100 is an object vector; 1000 means reconstruct camera
  motion from depth instead. Other large marker values must not be used as motion.
  Experiments uses 2000 to exclude GPS pixels from blur, not as physical motion.
- Sample the top-left `viewportExtent` area of `textureExtent`: normalized scene
  UV maps to texture UV multiplied by their component-wise ratio. Extents are
  host pixels and include the actual independent X/Y render scales.
- Handles are borrowed. Record appropriately synchronized reads on the renderer's
  queue at your integration point, keep the target in `GENERAL`, and do not cache
  handles across renderer work, resolution changes or shutdown. The query adds
  no barriers, submissions, GPU/CPU waits, readbacks or allocations.

The interface does not add a scene-motion composition pass or apply the blur's
smoothing, knee, shutter scale, clamping or neighbor spreading. With no consumer
request, generation follows the existing blur/view settings; no extra GPU work
is scheduled, and demand is cached rather than adding a per-draw consumer check.
Transparency, missing depth, deforming geometry, split-screen view selection and
HFR-interpolated histories still need consumer-specific handling. This is not a
temporal-upscaler integration. `motion_camera_test` checks raw versus smoothed
camera lookup, cuts, snapshot lifetime and overwritten picture history.
