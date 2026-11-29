# /gr 2026-11-29: how theHunterCotW-VR draws two eyes per frame on Apex, set against our open rows

Source: https://github.com/vaas993/theHunterCotW-VR (GPL-3.0, v1.4.1 on 2026-09-28): `src/cotwvr/frame_hook.cpp`,
`docs/TIER1_FOV_PLAN.md`, `docs/ARCHITECTURE.md` §4b, `docs/HUD_PLAN.md`. It is a sibling Apex build, so use these
as patterns, never as offsets. [reported] unless tagged otherwise.

## First-drawn eye falls back to the game-camera framing

- Their frame driver runs `BUILD(this, desc)` -> `SUBMIT(desc)` -> `PRESENT-PATH(this, dt)`. "The camera lever runs
  inside BUILD", and "the build only fills a description that the submit consumes". So the second eye is **BUILD +
  SUBMIT + PRESENT-PATH replayed**, with the engine's own arguments. Running SUBMIT alone again gave "no depth
  despite the eye offset being applied twice". The engine is told "eye 0" again at the end of each pair
  (`SetRenderEye(0)`), before the next BUILD.
- [hypothesis] For Mad Max: DrawFrame reads per-frame camera records at `[R+0x308]` (frame mod 3) that the game
  thread fills, plus snapshot S. If eye 0's camera is written into S after the game thread has already built that
  frame's records, the first DrawFrame draws from the game camera. That matches the symptom. Check whether the
  first eye's write lands before or after the game thread's record fill for the same frame. Their answer was to
  apply the eye where the build happens, not where the draw happens.

## Time and per-frame work in a replay (fits the dossier's dt `[R+0x188c]` and the fade timer)

- Their replay had to tell the engine "no time passed": zero the frame-delta fields in the description and the
  present-path `dt` argument, and keep the engine's time object (baseline timestamp at `+0x70`) from ticking twice.
  Otherwise the world ran at double speed, then slow. Audio, timers and particles that run once per view are the
  same kind of bug (their prior-art lesson 17).
- The OpenXR frame is submitted once, on the second pass. Running the whole wait/begin/end loop twice put the
  runtime out of step for good.

## Stale head pose in jitter reports

- ARCHITECTURE §4b: send the pose the frame was **rendered from**, kept before it is overwritten, not a newly
  located one. Their judder was this ordering bug.

## Culling follows the game camera (cyan wedge)

- TIER1_FOV_PLAN: Apex terrain culls in the hull shader from the shared view-projection. Vegetation culls in a
  compute pass against CPU-built plane equations plus an LOD FOV. General object culling is CPU-side. One FOV
  scalar (their `camera+0x450`) feeds all of it. Their route: **widen the engine FOV** so one symmetric frustum
  covers both eyes, render once, and show each eye an off-centre crop with the runtime's own fov. Culling,
  shadows and vegetation then stay consistent. The doc lists A/B tests to tell culling pop from streaming.
- deca's Mad Max profile lists `terrain/hp/occluder/` (baked occluders). [reported, https://github.com/kk49/deca]
  [hypothesis] Mad Max also occlusion-culls from one camera. A per-eye render needs either a widened game FOV
  (the theHunter route) or the eye position fed to the cull. A per-eye matrix alone will not change what is culled.

## HUD

- HUD_PLAN: they place the HUD by scaling the viewport about its centre for HUD draws. Shader hashes are only a
  partial sample, because several HUD parts share one shader. For Mad Max, the 3D-fix `w == 1` test (see
  `2026-11-29-gr-stereo-fix-shader-map.md`) is a structural signal to try first.
