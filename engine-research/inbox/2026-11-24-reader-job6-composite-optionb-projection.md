# Reader job 6: composite history, Option B draft, projection consumers (2026-11-24)

Static reading only. Nothing was launched. Tags: [measured] = read straight from the exe bytes or the disassembly;
[inferred-static] = my reading of the code; [hypothesis] = a guess still to be tested.

## Short answers

1. **The composite has no TAA and no reprojection history that one DrawFrame call writes and the next call reads.** I found two time-driven things inside it. [inferred-static]
   - **The fade / flash timers.** 0x14088fc60 is called inside the composite and advances by dt. Your `first_dt0` fix already covers it.
   - **The exposure / luminance ring.** It is advanced once per GAME frame (0x1408960c0 → 0x14088f5a0, called from game code at 0x140370a08), not per DrawFrame call. Both eyes read the previous frame's slot and write the same current slot. That is consistent across eyes, so nothing needs saving.

   So the doubled car is probably not composite history. Your b013 test (a) agrees: both eyes were identical with two draws and no shift.
2. **Option B is drafted and compile-checked (clean with -Wall -Wextra, exports MATCH).** Location: `~/github-backups/staging/mad-max/mmvr_optionb_draft/`.
   - It is a copy of `dev-archive/mmvr`, taken at the b013 state, with `src/mmvr_stereo.cpp` extended. `optionb.diff` is the diff against dev-archive at the time of copying.
   - Ini key **`option_b`**, default 0. It is installed only when set to 1 at start, and is live after that.
   - Details are in section B.
3. **Projection: the game rebuilds a SYMMETRIC projection from FOV scalars in many places, so it never sees your off-axis S+0x154.** [inferred-static]
   - The rebuilding code reads the context's FOV, aspect and near fields, which the context fill copies every call from S+0x59c / +0x5a8 / +0x5ac / +0x5a4. It does not read S+0x154.
   - The rebuild goes through the symmetric builder **0x1409ee7d0**, which has nine callers:
     - post stages 0x1408934a0, 0x140894080, 0x140894840;
     - pass functions 0x1408e9c31, 0x1408eaca0, 0x1408eb160, 0x1408ec380, 0x1408ed408, 0x1408efcc3.
   - Each of these runs on every DrawFrame call; none caches between calls.
   - The context fill also copies PrevProj +0x214, PrevView +0x254 and PrevViewProj +0x294 from S every call. Your eye pose leaves those as the game camera's.
   - **Smallest fix to try:**
     - (a) Make each eye's projection symmetric, with half-angles `max(|left|,|right|)` and `max(|up|,|down|)`. Submit that same symmetric FOV to OpenXR. Write the matching vertical FOV and aspect into S, so every rebuild agrees with S+0x154. Fields to write per eye: **S+0x594, +0x598, +0x59c** (vertical FOV in radians; the game keeps all three equal when settled) and **S+0x5b8** (aspect).
     - (b) Write **S+0x214 = eye Proj, S+0x254 = eye View, S+0x294 = eye ViewProj** per eye, so the camera's own motion gives zero motion vectors.
   - **Not explained yet:** why only the SECOND call shows it, when the first call is clean. I found no per-call cache of the projection. The candidates I could not rule out are in section C, with a two-switch live test that tells them apart.

## A. Inside the composite 0x140895fe0 [measured / inferred-static]

`composite(P, dt, out, r9, s20, s28, s30)`, where P = `0x1408c5000(X)` is the post-processing object:
- It writes its parameters into `C = [P+0x178]`:
  - C+0x40 = 1
  - C+0x08 = r9 (`[R+0x1fe8]`, or `[R+0x1fd8]` when `[R+0x2100]` = 0)
  - C+0x10 = `[R+0x1fc8]`, C+0x18 = `[R+0x1fa8]`, C+0x20 = `[R+0x1f30]`
  - C+0x28 = out (`[R+0x2010]`, or `[R+0x140]`)
  - C+0x38 = P
  - C+0x44 clamped to 0..2
- It calls **0x14088fc60(P)**: fade / flash accumulators at P+0x244..+0x270, advanced with dt.
- If `[P+0x3c8]` is set and `[P+0x23d]` = 0, it calls **0x140881d10(pass, [P+0x3b0], [P+0x3b8])**. That queues the CRenderBlockPostEffects block (vtable 0x141292f08) into the CPostEffectPass at `[P+0x3c8]` (vtable 0x1412927a0, pass type 0x83, through 0x1408c9ce0). Then `pass->vfunc0` = **0x140881d60** executes it at once, through the normal pass executor.
- The post-effects draw is `CRenderBlockPostEffects` slot 0xd8 = **0x1408c05d0**. It runs this stage chain in order:
  - 0x14087e020, 0x140880ad0 (exposure), 0x14088c180, 0x140880ad0, 0x140894840 (symmetric projection rebuild)
  - 0x14087cac0, 0x14087e460, 0x140881a20, 0x14087f0f0
  - 0x140893470 (calls 0x1408934a0: projection rebuild), 0x140880960 (exposure)
  - 0x140894f90, 0x140894080 (projection rebuild), 0x140880320 (empty), 0x14088da20 (tonemap / final), 0x14087e020
- Exposure object E = `[P+0x128]`:
  - Luminance ring: size at E+0x580 (= 0x20 entries, used as 16 pairs), slot at E+0x584. Each call reads pair `slot*2+2` and writes pair `slot*2`.
  - Two ping-pong indices, E+0x298 and E+0x538, toggled `(x-1)&1`.
  - All three are advanced only by 0x14088f5a0, which is called from 0x1408960c0, which is called from game code 0x140370a08. That is **once per game frame** [inferred-static].
  - So within one frame both DrawFrame calls use the same slots. The second call overwrites the first call's luminance with its own, which is harmless.
- History copies: the copy wrapper 0x140f26600 (CopyResource / ResolveSubresource) is called from pass pre-execute 0x1408df790 (pass vtable slot 1) at 0x1408df956 / 0x1408dfa76, when certain pass flags are set. That is a scene copy taken inside each pass call, made and consumed within one call, so it does not cross eyes [inferred-static].
- **Nothing to save or restore in the composite beyond dt.** If a picture-dependent cross-eye effect remains, it is not in the composite chain [hypothesis].

## B. Option B draft (staging/mad-max/mmvr_optionb_draft/src/mmvr_stereo.cpp)

How it works:
- **ini `option_b`** (default 0). When it is 1 at start, `optionb_install()` checks all 11 call sites against their targets. Any mismatch logs a message and leaves Option B off.
- If all match, it redirects DrawFrame's context-fill call (0x89f92f → 0x8dfc10) to `ob_ctx_fill` through a near jump stub, the same mechanism as the DrawFrame call hook.
- With Option B off, `ob_ctx_fill` just calls the original.

Per frame, when on, `dsf_wrapper` calls `ob_draw` with ONE `DrawFrame(R)` and nothing skipped:
1. `ob_ctx_fill`, first eye:
   - pose S (same head_pose / shift modes as now)
   - `ctx_fill(ctx, S)`
   - `ob_scene_and_composite(R, ctx)`, which re-issues DrawFrame 0x89f934..0x89fa73 with DrawFrame's own arguments:
     - `0x8dd2f0(X, R+0x8f0, 0)`, `0x8ddd60(X, [R+0x1808], 0)`, `P = 0x8c5000(X)`
     - if `[R+0x20b3]`: `0x8f5130(X)`, `settarget(dc, [R+0x1f90], 0)`, `0x8f69f0(X)`
     - `settarget(dc, [R+0x2100] ? [R+0x1ff8] : [R+0x1fb8], 1)`, `clear(dc, 0x3c, {c,c,c,0}, 0.0, 0)` (c = float at 0x11a8abc, 1e-4 [measured])
     - `0x8f6b60(X)`, `settarget(dc, out, 1)`
     - **`composite(P, 0.0f, out, r9, s20, s28, s30)`**, with dt = 0 here, so time advances only in the second eye
   - `capture(first eye)`
   - S restored from the saved copy
   - redo DrawFrame's pre-steps for the next eye: `settarget(dc, [R+0x1ea0], 0)`, `0x8c54d0(R+0x8f0, 0, dc)`
   - pose S for the second eye, `ctx_fill(ctx, S)`, return into DrawFrame
2. DrawFrame then carries on normally for the second eye: constants, passes, composite with the real dt, GUI, fade, flips and countdown, each once. Then `ob_draw` captures the second eye and restores S.

Implications:
- `gui_once` and `first_dt0` are not needed on this path: the GUI and fade run only in the second eye's part.
- The GUI timing race from job 5 is not reintroduced. The single GUI draw runs later than in mono by one scene pass.

Unverified [hypothesis]:
- (i) That `capture()` at that point gets the first eye's composite output. It captures the back buffer, or your private copy in mode 2, exactly as now. If the composite output `[R+0x2010]` only reaches the back buffer later, capture `out` (the same pointer the draft passes to the composite) instead.
- (ii) The draft passes P through even if NULL. DrawFrame itself never checks it.
- Watchdog `g_step_draw` values and TRACE lines are kept in the same scheme.

Build: `bash build.sh` inside that folder, using its own gen/obj/build. The result is `build/dxgi.dll` (110,592 bytes), with `verify_exports: MATCH 19/19`. Nothing outside staging was written.

## C. Projection and view consumers on the draw thread (job 6 addition)

Per DrawFrame call [inferred-static]:
- **Context fill 0x1408dfc10(ctx, S)**, run for the main ctx R+0x8f0 at 0x89f92f and for every pass context (pass+0x1a10) at 0x8f1f2b / 0x8f24be / 0x879069, always with `S = [GFX+0x5e8]`. It copies:
  - VP +0x1d4, PrevView +0x254, PrevProj +0x214, PrevVP +0x294, View +0x194, Proj +0x154
  - FOV +0x59c, near +0x5a8, far +0x5ac, +0x560..+0x574, +0x5a4, and (from +0x578) a divisor
  - Exception: pass contexts whose `ctx+0xeec` bit 1 is set read per-frame camera records `[R+0x308]+0xc14...` / `+0x16550...` instead of S. Their index is the frame counter mod 3 (`[0x1416edc0c]`) and the pass type at `ctx+0x104c`: 0x31 and up = sub-views (cascades or faces, 0x1588 apart); -0x5f..-0x5d = three special views.
  - Those records are filled by game-thread code (0x14071561f, 0x140716378, 0x1408b5bd0, 0x140913b87), so **these views never see your eye pose** [inferred-static]. This is a candidate for anything drawn through such a view, for example shadow cascades or reflection.
- **Symmetric projection rebuilds** through 0x1409ee7d0, from the ctx FOV, aspect and near fields (ctx+0xefc / +0xf00 / +0xf04 / +0xf10) and the ctx camera matrix (ctx+0xe7c..+0xeb8):
  - post: 0x140894840 (call at 0x140894e55, then ×View via 0x140047d70, uploaded with 0x140f2a410), 0x140894080, 0x1408934a0
  - passes: 0x1408e9c31, 0x1408eaca0, 0x1408eb160, 0x1408ec380, 0x1408ed408, 0x1408efcc3
  - These see the game's FOV and aspect, because the off-axis eye projection lives only in S+0x154. With a 97x65 eye projection against an 87x56 rebuild, every effect that reconstructs position from depth (deferred lights, fog, sky, the post stages) is mis-registered. That would give the dark ground [hypothesis].
- **Once per GAME frame** (the same for both calls): frame counter 0x1416edc08, slots 0x141854ef0 / 0x1416edc10 / 0x141854ef4, ring X+0x268, exposure E+0x584 / +0x298 / +0x538, special-view records. GPU query rings are indexed by frame mod 2 / mod 4 (0x1408b58b0 / 0x1408b5910: Begin / End into the same slot). If both calls issue queries into one slot, occlusion results come from the second call [hypothesis: could hide or show objects wrongly].

Why only the second call (open):
- Your test (a) rules out general state leakage.
- What is left must depend on the eye projection being off-axis or wider. My best static candidates [hypothesis]:
  - (1) Something keyed to the game frame caches data derived from the first call's projection, for example the occlusion-query slot (queries from call 1 read in call 2) or the per-frame camera records;
  - (2) a consumer that reads PrevProj / PrevVP, which are left as the game camera's in both calls but compared against an eye projection that differs between the two calls.
- Live test to tell them apart:
  - **T1:** head_pose=1 with the game's own Proj kept (rotation and position only). If the second eye is clean, the trigger is the projection.
  - **T2:** symmetric eye projection plus S+0x594/+0x598/+0x59c/+0x5b8 written per eye, plus S+0x214/+0x254/+0x294 = the eye's Proj / View / ViewProj. If the second eye is clean, ship T2.
  - **T3**, if T2 still fails: write the eye's Prev* only, to isolate (2).

## Staging files (~/github-backups/staging/mad-max/)

- `mmvr_optionb_draft/`: sources, build.sh, build/dxgi.dll, optionb.diff
- `work/f_ctxfill.txt`, `work/f_drawframe.txt`, `work/f_gmmdraw.txt`: disassembly dumps
