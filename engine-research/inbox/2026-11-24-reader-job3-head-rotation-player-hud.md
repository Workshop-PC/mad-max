# Mad Max (GOG) - reader job 3: what else in the snapshot S depends on the camera, player access, HUD

Static only. VA = RVA + 0x140000000. S = `[GFX+0x5e8]` = R+0x310 (the per-frame camera snapshot, same layout as the
camera object `[GFX+0x5e0]`), GFX = `*(void**)0x141715f90`.
Tags: [measured] read from the file; [inferred-static] reasoning from code; [hypothesis] unchecked.

## Short answers

1. **Head rotation:** besides View +0x194, CamWorld +0x54, Proj +0x154 and ViewProj +0x1d4, the draw thread reads the
   **previous-frame** set: PrevCamWorld +0x14 (prev eye at +0x44), PrevProj +0x214, PrevView +0x254 and PrevViewProj
   +0x294. They are used **only for motion vectors / the motion-blur reprojection** [inferred-static, medium-high].
   - Keep one history per eye: last frame's values for that eye. Or set Prev = current; the camera then adds no
     motion vectors, which is the right choice with MotionBlur=0.
   - +0x74 is just CamWorld's forward row, so it rotates with CamWorld.
   - +0xd4 (translation at +0x104) is NOT read by the passes. It is read by game logic (about 37 sites) and by a few
     camera-side routines [measured use-scan]. Leave it.
2. **Off-axis projection: partly NOT safe.** The main geometry, GlobalConstants and per-object WVP all use the stored
   matrices (+0x154 / +0x1d4 → ctx+0xcf0 / +0xd70 / +0xd30). Your asymmetric Proj survives there [measured].
   - However, **9 pass/post routines rebuild a symmetric projection from scalars**. The builder is
     `0x1409ee7d0(out, fov, aspect, far, near-on-stack)`, a sin/cos perspective builder [inferred-static, high]. Its
     inputs are ctx+0xefc (from S+0x59c), aspect ctx+0xf10, near ctx+0xf00 (S+0x5a8) and far ctx+0xf04 (S+0x5ac).
     It then multiplies by the camera rotation (ctx+0xe7c..).
   - Callers [measured]:
     - 0x1408936c1, 0x14089458c, 0x140894e55: in the post / composite code next to DoF and motion blur;
     - 0x1408e9eb0, 0x1408eaee7, 0x1408eb35f, 0x1408ec5e1, 0x1408ed64c, 0x1408effd7: pass code that also reads
       ctx+0xcb0 / +0xd30. Likely shadow-cascade fitting or light volumes [hypothesis].
   - Expect a small mismatch in those effects, such as fog/sky rays, depth of field and shadow-cascade coverage at
     the outer edge of each eye. Mitigation: set S+0x59c to the eye's full vertical FOV, and the aspect (ctx+0xf10)
     to the eye's aspect. Do NOT change S+0x598.
   - S+0x598 (the base FOV, radians) is read only by game-side code (culling, debug frustum, getters), not by the
     render contexts [measured use-scan: the ctx fill copies 0x59c, 0x5a4, 0x5a8, 0x5ac, never 0x598].
3. **HUD:** 0x14088fad0 is NOT the HUD. It is a full-screen fade/overlay controller: fade alpha at +0x278 with
   fade-in/out flags +0x24e/+0x24f, then it calls an overlay object's vfunc 0 at +0x3d0 [measured].
   - The GUI/HUD is most likely the pass list run by **0x1408f6d20**. DrawFrame calls it with render target
     `[R+0x2008]` bound, after the 3D composite. Your b003 loading-screen stack went 8ef7c6 < ... < 8f6df1, which is
     inside 0x1408f6d20 [inferred-static, medium].
   - Drawing it on its own: bind your own render target and clear it, then call 0x1408f6d20 with rcx = the global it
     normally gets (loaded at 0x14089fb04: `*(void**)0x141715b80`). Do this once per
     frame, and skip it inside the two eye DrawFrames [hypothesis; the passes in that list may bind their own target].

## 1. Snapshot / camera fields: what they are and what to do per eye

| S offset | What | Read by (render side) | Per eye? |
|---|---|---|---|
| +0x14 (4x4; translation +0x44/48/4c) | **previous-frame CamWorld**; prev eye = +0x44 | ctx+0xe70 (prev eye) → per-object prev-position constants (0x1408cd4b0 at 0x1408e8052) | history per eye, or = current |
| +0x54 (4x4; rows +0x54 right, +0x64 up, **+0x74 forward**, **+0x84 eye**) | CamWorld (camera to world) | ctx+0xe7c..0xebb, ctx+0xee0 (eye), Globals[4]/[9]; the HUD-side object at 0x14088ca02 / 0x14088cb93 also reads +0x54..+0x84 (3D markers?) | YES (rotate + translate) |
| +0x94, +0x114 | 4x4s, role unknown | no render-side read found | leave |
| +0xd4 (4x4; translation +0x104) | a second camera-world-like matrix (game reference / listener / LOD camera?) | not by passes; 37 game-logic sites read +0x104, the snapshot readers at 0x140681111.. read +0xd4/+0x104 | leave (don't move game logic) |
| **+0x154** | Proj | ctx+0xcf0, ctx+0xd70 | YES (off-axis) |
| **+0x194** | View | ctx+0xcb0, ctx+0xd70 | YES |
| **+0x1d4** | ViewProj (full) | Globals[0..3] (0x1408dd839), ctx+0xd30 → per-pass Globals (0x1408ddbc0), inverted for the reprojection at 0x14089564a | YES |
| +0x214 | **PrevProj** | ctx+0xdf0 → 0x1408cd4b0 (prev-matrix build) | history / = current |
| +0x254 | **PrevView** | ctx+0xdb0 → 0x1408cd4b0 | history / = current |
| +0x294 | **PrevViewProj** | ctx+0xe30 → combined with inverse(ViewProj) in 0x140894f90 (camera reprojection, motion blur) | history / = current |
| +0x2d4..+0x3d4 | more 4x4s (copied by the snapshot memcpy) | no reads found | leave |
| +0x534..+0x557 | misc fields (copied) | — | leave |
| +0x55e | flags | many | leave |
| **+0x598** | base FOV, radians (pi/2 written at 0x1408a0233) | game-side only | leave |
| +0x59c | **effective vertical FOV fed to the rebuilt projections** (ctx+0xefc) | the 9 builder callers above | set to the eye's full vertical FOV |
| +0x5a4 | ctx+0xef8 | some post code | leave |
| +0x5a8 / +0x5ac | near / far (ctx+0xf00 / ctx+0xf04); also depth linearisation in post (0x14087df46, 0x140894ea2) | many | leave (b004 measured reversed infinite depth: keep the same near) |
| (ctx+0xf10) | aspect | the builder | the eye's aspect if it differs |

Evidence for the "Prev" set [measured code]:
- 0x1408e7c30 calls `0x1408cd4b0(out, ctx+0xcb0 View, ctx+0xcf0 Proj, ctx+0xee0 eye)` for the current frame, then
  `0x1408cd4b0(out2, ctx+0xdb0, ctx+0xdf0, ctx+0xe70)` for the second set. ctx+0xdb0, +0xdf0 and +0xe70 come from
  S+0x254, +0x214 and +0x44.
- 0x140894f90 builds inverse(ctx+0xd30) (0x1409eea60), then combines it with ctx+0xe30 (S+0x294): a
  current→previous clip-space reprojection.
- The game has no TAA (FXAA only), so these matter only for motion blur and the velocity buffer [inferred].

## 2. Player / room-scale (partial)

- **Local player character pointer:** `char = *(*( *(void**)0x141715fb8 + 0x37a8) + 0x20)` [measured, from the
  native behind the script function `GetPlayerCharacter` (0x1402d35b0): `0x1400fbf10(mgr) = [[mgr+0x37a8]+0x20]`].
- RTTI classes present: `CPlayer`, `CCharacter` (vtable 0x1411c0da8), `CPlayerStateObject`, `CLocomotionGraph`,
  `CAvatar`, `CPlayerAimRaycastFilter`.
- The camera knows the player through the camera director / modifiers, e.g. `CCameraTargetObjectModifier` and
  `CCameraVehicleOffsetModifier`. Not traced yet.
- **Not found yet:** the world-matrix and yaw offsets inside CCharacter, and the input → velocity point.
- The script layer's `ObjectGetTransform` / `SetTransform` go through a virtual at script-object vtable +0xb0, not
  directly through CCharacter; tracing that through the script wrapper took too long for this job.
- Fastest route [hypothesis, cheap live]: read `char` with the chain above. Dump its first 0x600 bytes and search for a
  row-major 4x4 whose translation is within a few metres of Globals[9] (on foot, third-person) and whose fourth
  column is (0,0,0,1). The forward row then gives yaw = atan2(fwd.x, fwd.z). Hand me the offset and I will find the
  writer (the locomotion update) and the input/velocity point statically, the way the Hard Reset dossier section 2
  was built.

## 3. HUD details
- DrawFrame order around the HUD:
  1. scene groups 0x1408f5130 / 0x1408f69f0 / 0x1408f6b60 → composite 0x140895fe0;
  2. optional copy 0x140f26600 if `[R+0x100]`;
  3. **bind `[R+0x2008]` → 0x1408f6d20 (overlay/GUI pass list) → bind `[R+0x1ea0]`**;
  4. fade controller 0x14088fad0.
- 0x1408f6d20 walks a list of pass objects (each with `+0x19ec` pass id and `+0x41` enable byte) and calls vfunc 0 on
  each [measured]. The main scene list 0x1408f69f0 has the same shape.
- For the stereo b005: if the HUD should sit only in a VR layer, no-op 0x1408f6d20 inside both eye calls and run it
  once into your own render target. Check live that the GUI really is in that list: count its draws and see whether
  the minimap disappears when it is skipped.

## Scripts
`~/github-backups/staging/mad-max/work/`:
- `useoff.py`: which snapshot/camera offsets the code reads after `[GFX+0x5e0/0x5e8]`.
- `feat2.py`, `scanpat.py`, `fn.py`, `pdata.py`.
