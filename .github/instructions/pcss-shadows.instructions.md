---
description: "SpeedBreaker experimental PCSS sun shadows: implementation, settings, diagnostics and verification"
applyTo: "runtime/gpu/shader_translator.cpp,runtime/gpu/shader_translator.h,runtime/gpu/renderer.cpp,runtime/gpu/shadow_auto.h,runtime/user/settings.cpp,runtime/user/settings.h,tests/shadow_pcf_test.cpp,tests/shadow_auto_test.cpp,tests/settings_scaling_test.cpp"
---

# PCSS sun shadows

## Context (2027-01-01)

- Development branch: `PCSS-experimental`, worktree `speedbreaker-PCSS-experimental`. Merge
  `e7ccf97` updates it from v0.1.9 Windows beta 1 to upstream `main` `7877da4` (v0.2.11
  `f4ee078` plus README changes). The earlier PCSS implementation remains in history at `0aff028`.
- The deleted local branches `shadow-pcss-pr` (`b7cdf57`) and `shadow-pcss-testing` (`69cb276`)
  are in git history/reflogs. The PR branch had the same rotated Poisson shader as `0aff028`;
  testing used an older spiral. Both had an older independent shadow-resolution setting and
  `NFSMW_PCSS_AB`; upstream now has its own shadow-resolution controls.
- Never run the game yourself. Build and install the executable into the existing game folder,
  verify its hash, and ask the user to test visuals. Compilation and shader tests do not establish
  visual correctness or performance.
- Windows build installed 2027-01-02: SHA-256
  `64DF335848041676660199207EE0E27C0F031ABC012DE3D84DE84FFB2084C878`. The build has the
  PCSS port and feedback changes on merge `e7ccf97`; source and installed hashes matched. Those
  changes are committed and pushed as `3259a7b` on `fork/PCSS-experimental`.
- Steam Deck build installed 2027-01-02 from commit `3259a7b`: bundle version
  `SpeedBreaker v0.2.11 (3259a7b, built 2027-01-02), SteamOS x86_64`, installed
  `lib/SpeedBreaker` SHA-256 `841d18751770035a8a5865662b17d60ce2790f80110801df0745f08b0c0eaef0`
  (verified against the WSL build). WSL clone is on `PCSS-experimental` at `3259a7b`; Fedora
  license workaround reverted after packaging.
- Startup on 2027-01-02 detected `portable.txt` and loaded the portable settings, but showed
  the installer because the previously used `data/game` folder was empty. The 2026-12-30 log
  identifies the previous install as the USA release. The reason its files disappeared is unknown;
  the user reinstalled the game and confirmed it starts. Preserve the existing settings and saves.
- Shadow-mode switching on 2027-01-02: `02-14-13.log` loaded 12,083 KB of an older pipeline
  cache and recorded 2.64 s and 8.23 s consecutive pipeline-wait hitches when switching from
  Smooth through Classic to PCSS. In `02-23-49.log`, after the user cleared the cache, 0 KB was
  loaded and the corresponding Classic and PCSS hitches were 288 ms and 371 ms. SPIR-V cache
  hits were zero before the PCSS switch. The cause of the difference is unproven; driver caching
  and different scenes remain possible factors. The tentative Smooth-fallback change was undone.

## Current implementation

- Settings > Graphics > Shadow Edges: Auto / Smooth / Classic / PCSS (experimental). Auto,
  Smooth and Classic retain upstream behavior. PCSS is opt-in and saved as
  `[video].shadow_edges = "pcss"`; `NFSMW_SHADOW_EDGES=pcss` overrides it for one run.
  Legacy `[video].shadow_filtering` values `pcss` and `original` migrate to PCSS and Classic
  respectively, unless the file already has a valid `shadow_edges`.
- The upstream Smooth translator's `PlanShadowPcf` identifies complete guarded 9-tap receiver
  groups and their compares. PCSS reuses this plan, its tap reconstruction and control-flow
  safeguards, rather than the old independent tap tracking. It searches eight rotated Poisson
  blocker samples, caches the resulting radius per group and reference depth, and filters each
  of the nine taps with bilinearly weighted depth comparisons from `textureGather`.
- PCSS is gated per tap group by guest format 22/23 and 1600x1600 dimensions; that heuristic
  does not prove a sun-map binding. Other matching textures keep the upstream Smooth filtering.
  Radius is measured in original 1600-wide map texels and scaled
  per axis through normalized UVs so non-square and scaled host maps retain the intended footprint.
  Blocker fetches outside the map use depth 1.0; filtering uses the shadow sampler's border behavior.
- `NFSMW_PCSS_SCALE` defaults to 400 (valid 0.01..1000000); `NFSMW_PCSS_MAX_RADIUS` defaults to
  8 original-map texels (valid 1..64). They are read once when a PCSS shader variant compiles;
  invalid values are logged and replaced with defaults.
- PCSS uses pipeline `pad` bit 6 and pixel-module key bit 41, separate from Classic (bit 4),
  motion vectors and Android bloom. `NFSMW_SHADOW_AB` Classic/Smooth variants override PCSS
  during the corresponding A/B window.
- `[shadow-pcss]` reports each receiver shader translated for PCSS and any fallback to Smooth.
  Translation does not itself prove that the draw bound the sun shadow map.
- `tests/shadow_pcf_test.cpp` checks the same receiver groups and pattern rejection in PCSS and
  Smooth, emits PCSS GLSL and compiles it with glslang when shader fixtures are available.
  Settings and device policy are tested in `settings_scaling_test` and `shadow_auto_test`.
- The Windows build and 64 focused shadow, shader, motion and settings tests passed on 2027-01-02,
  including PCSS GLSL compilation for all 17 matching shaders in the current capture.
- The 2027-01-01 arrest shader capture contains 40 pixel shaders and 17 matching receiver
  patterns, including the 13 previously enumerated by upstream's test. All 17 generated PCSS
  variants compiled with glslang; the four additional matches are not assumed to be sun shadows.
- Visual quality, performance and interaction with every scene remain unverified; the user ran
  the diagnostic build but supplied no visual or performance verdict. In particular, check moving
  shadows, non-square/scaled maps, shadow-map boundaries, switching modes live, and motion blur
  on/off.

## PR feedback and remaining work (2027-01-02)

- [Upstream PR #43](https://github.com/SpeedBreakerProject/speedbreaker/pull/43) was closed
  unmerged; the maintainer took the shadow-resolution work separately and requested PCSS as a
  later PR. v0.2.11 has since added its own Shadow Resolution and Shadow Edges settings.
- The new PCSS variant keeps the ordinary translation's GLSL unchanged and has translator and
  GLSL compilation tests. The shader-fixture tests skip without the dumped game shaders; none
  establishes Mac/iOS driver compatibility or a complete game image.
- A completed PCSS pipeline failure retries Smooth with only the PCSS bit cleared; pending behavior
  remains unchanged, and the retry preserves motion and attachment variants. Pixel-module creation
  errors on PCSS variants are recoverable except device loss. Policy tests cover key preservation
  and pending/failure decisions, but no real or forced driver failure has exercised the complete
  retry path. Apple compiler crashes and device loss may not be recoverable.
- In the 17 captured matching shaders, 16 of 18 groups now skip the four Smooth gathers while
  PCSS is active; the other two retain them for raw tap reconstruction. Non-PCSS textures still
  gather for Smooth. This is a shader-structure reduction, not a measured performance gain.
- `NFSMW_LOG_PCSS_BINDINGS=1` enables bounded `[shadow-pcss] binding` diagnostics on PCSS-eligible
  draws: shader hash, fetch slot, guest base, dimensions and format. The logger correlates the base
  with observed full 1600x1600 depth resolves, including at 1x, and checks guest write sequence.
  "correlated depth resolve" is evidence of provenance, **not proof** of the light/view identity;
  "unobserved", changed/unavailable sequences and other resolves remain inconclusive. The logger
  deduplicates by shader/slot/base/size/format/evidence and stops after 1024 entries, so it does not
  record every draw. It can affect timing: do not use it for benchmarks.
- **In-game binding run (2027-01-02 03:02:12, NVIDIA RTX 5070 Ti, Windows):** all 13 upstream
  receiver shaders translated for PCSS (14 groups; `ps_9a81af49c72455cc` has two groups on slot 6)
  and each was observed with a 1600x1600 format-22 map correlated to a current full depth resolve
  from EDRAM depth base 48, pitch 1600 (the sun map target): 11 shaders on `0321E000`, and
  `ps_48553c3b04eb9b2f` / `ps_781d5cda69b100b2` on `0285A000`; both bases resolve from the same
  depth target in the logged frames. This is the two-stage shadow resolve pattern. Three
  transient non-sun bindings appeared first on matching receivers: `ps_44c366e23ae5d695` slot 1
  at 32x32 format 18 (`19D38000`), `ps_e53b1f5c8a7bdaa0` slot 3 at 1x1 format 0 (`00000000`),
  and `ps_672e3ab309ec00b0` slot 3 at 256x256 format 6 (`1A840000`); each same shader later bound a
  correlated 1600x1600 map. The runtime gate excludes these transient maps (Smooth result), but
  the logger did not record draw counts or actual visuals. The four additional capture-only
  matches (`0f923c4d3373d76e`, `61f7a6772fbfba6e`, `89deed2d6d3d21de`, `d6a3804d9fdcba6e`) did
  not translate or bind in this run, so their actual bindings remain unknown. No `using Smooth`,
  pipeline failure or other fallback line occurred; successful pipeline waits do not exercise
  the failure fallback.
- Mac/iOS execution remains untested; the old car shader crashed Apple's Metal compiler. Measure
  the current shader and leave Apple hardware testing to the maintainer. The old Steam Deck garage
  figures do not measure this implementation. The user rejected the existing A/B harness: after
  feedback is addressed, port to a clone of `boot-to-race` for automated race benchmarking. First,
  the user will test screen-fixed Poisson noise on Steam Deck; never run the game yourself.
- **Still required:** user visual checks of quality and scaled-map behavior; actual bindings of
  the four additional capture-only matches; verify the fallback on a recoverable failure; inspect
  the moving noise on Deck; measure performance in the later automated race.
