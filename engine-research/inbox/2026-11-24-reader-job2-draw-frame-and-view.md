# Mad Max (GOG) - reader job 2: the draw-thread frame, the per-view data, and where to split per eye

Static only (MadMax.exe GOG; VA = RVA + 0x140000000). It builds on the b003/b004 live stacks the coordinator sent.
Tags: [measured] read from the file; [inferred-static] reasoning from the code; [hypothesis] not checked yet.

## Short answers first

1. **The per-frame draw is `DrawFrame(R)` at VA 0x14089f820** (RVA 0x89f820). It contains the return addresses
   0x89f98c, 0x89f9aa and 0x89fa07 [measured].
   - The draw-thread loop is **0x1408a1aa0**. Each turn it waits on the kick event `[t+8]`, takes a lock `[t+0x50]`,
     calls `DrawFrame([t+0x20])` (return address 0x8a1ad5), sets the done event `[t+0x10]`, unlocks, and repeats
     [measured].
   - DrawFrame's only argument is the render-engine object `R` = `*(void**)0x141715b50`. There is no frame packet
     argument: the per-view data is a **camera snapshot the game thread copies into R+0x310** [measured].
2. **Calling DrawFrame twice is NOT safe as-is** [inferred-static, high]. Around the scene passes it also:
   - clears the target `[R+0x2008]`;
   - draws the HUD/UI (0x14088fad0);
   - may run 0x14089e200 (a capture/countdown on `[R+0x124]`);
   - **flips two double-buffer indices** (0x1408fabf0 and 0x1408faa90 both do `idx = 1 - idx` and then work on that
     slot's list);
   - updates frame timing stats.

   A second call would flip those buffers back. The safe split is to repeat only the scene part of DrawFrame per eye
   (see "Split plan").
3. **Where the ViewProj that 0x8d6c50 multiplies with comes from** [measured]:
   - The function is the `CRenderBlockGeneralMM` draw virtual (vtable slot 27, entry 0x1408d5d10, chunks to
     0x1408d6ca4). It is called as `block->Draw(ctx)` from the block loop 0x1408fd7f0 (`call [rax+0xd8]` at 0x1408fdaae).
   - It computes `WorldViewProj = World' x M`, where:
     - `M = *(float4x4*)(ctx + 0xd70)`, a **camera-relative ViewProj** (the view's translation is removed);
     - `World'` is the object world matrix with its translation made relative to the eye, `ctx + 0xee0` (x, y, z
       floats at 0xee0/0xee4/0xee8).
   - The multiply is 0x140038540. It then uploads with `SetConstants(d3dctx=[ctx+0xf18], slot, ofs, data, n)` =
     0x140f2a410 / 0x140f2a500. The dirty buffers are committed (Map) by 0x140f2b050 at 0x1408d6c4b.
   - **To shift an eye, overwrite `ctx+0xd70` (64 B) and `ctx+0xee0` (12 B) in every render context, or better
     the snapshot they are copied from (below).**

## The per-view data, end to end

### a) Game thread → snapshot (once per frame) [measured]
- **0x1408a9da0** is called once per frame from the main loop at 0x14027ccc0, with `this = R`. In order:
  1. QPC timing; `WaitForSingleObject([R+0x78], INFINITE)` waits for the previous draw to finish.
  2. Frame counter mod 3.
  3. `0x140889440(R, R+0x310, cam)` computes resolution-scale ratios.
  4. **`0x14076bd40(R+0x310, cam)` copies the active camera into the snapshot** (sixteen 0x40-byte blocks from
     +0x14 to +0x3d4, then fields +0x534..+0x5bc).
  5. `0x140886c50(R+0x310)`.
  6. **`[GFX+0x5e8] = R+0x310`** publishes the snapshot (written at 0x1408a9f3f).
  7. Then `SetEvent` / `SignalObjectAndWait` kicks the draw thread, or calls 0x14089f820 directly if there is no
     draw thread (0x1408aa1d3).
- GFX = `*(void**)0x141715f90` (about 140 code sites read it). **The active camera is `[GFX+0x5e0]`**; getter
  0x140878270. **The snapshot getter is 0x140878260, `return [GFX+0x5e8]`**.
- Because the game thread writes the snapshot only after waiting for the draw to finish, the draw thread may
  modify the snapshot while DrawFrame runs [inferred-static, high]. It is single-buffered: one copy per frame.

### b) Snapshot / camera object layout (same layout for the camera object and its copy)
| Offset | Content | Confidence |
|---|---|---|
| +0x54 | 4x4 camera-to-world matrix; **eye position = +0x84/+0x88/+0x8c** (its translation row) | inferred-static, high (copied to ctx+0xe7c and ctx+0xee0; used as Globals[4] and Globals[9], which b004 measured as the eye) |
| +0x74 / +0x78 / +0x7c | a row of the camera matrix (a direction) | inferred-static |
| +0xd4 | a 4x4 (another world/frustum matrix, translation at +0x104) | inferred-static |
| **+0x154** | **Projection** 4x4 (reversed infinite depth per b004) | inferred-static, high (copied to ctx+0xcf0 and multiplied) |
| **+0x194** | **View** 4x4 | inferred-static, high (copied to ctx+0xcb0; its translation is zeroed before the multiply) |
| **+0x1d4** | **ViewProj** 4x4 (full, world→clip) | measured: copied straight into GlobalConstants Globals[0..3] |
| +0x214, +0x254, +0x294 | more 4x4s (likely inverses / previous frame) | hypothesis |
| +0x55e | flags byte | measured |
| **+0x598** | **FOV, radians** (0x1408a0233 writes pi/2; culling uses tanf(fov*k)) | measured |
| +0x59c, +0x5a4, +0x5a8, +0x5ac | more projection parameters (near/far?), copied to ctx+0xefc/+0xef8/+0xf00/+0xf04 | hypothesis |

### c) Snapshot → render contexts (draw thread, once per context) [measured]
- **0x1408dfc10(ctx, view)** fills a render context from the snapshot:

  | ctx field | Source |
  |---|---|
  | ctx+0xcb0 View | view+0x194 |
  | ctx+0xcf0 Proj | view+0x154 |
  | **ctx+0xd70** | View with zeroed translation x Proj (the multiply is 0x140038540 at 0x1408e02b0) |
  | ctx+0xd30 | view+0x1d4 (in one branch) |
  | ctx+0xdb0 / ctx+0xdf0 / ctx+0xe30 | view+0x254 / +0x214 / +0x294 |
  | ctx+0xe7c..0xebb | view+0x54..0x93 (camera world) |
  | **ctx+0xee0** | eye (view+0x84) |
  | ctx+0xef8 / ctx+0xefc / ctx+0xf00 / ctx+0xf04 | view+0x5a4 / +0x59c / +0x5a8 / +0x5ac |

- Callers:
  - DrawFrame, for the main context at **R+0x8f0** (0x14089f92f). So the main view ViewProj sits at R+0x1660 and the
    eye at R+0x17d0.
  - Each pass object, for its own context at **pass+0x1a10** (0x1408f1f2b, inside the pass executor that calls
    0x1408f1100).
  - Both pass `view = [GFX+0x5e8]`. **So patching the snapshot reaches every pass's context.**
- Other context fields: ctx+0xeec flags; ctx+0xef0 frame slot (indexes the per-object matrices `rbx+0x20+slot*0x40`);
  ctx+0xf18 the D3D context wrapper; ctx+0x104c pass id.

### d) GlobalConstants (b0) CPU mirrors [measured]
- VS mirror at **0x141860300** (512 B): Globals[0..3] at 0x141860300, Globals[4] at 0x141860340, Globals[9] at
  0x141860390.
- PS mirror at **0x141860500** (2352 B).
- They are uploaded by `SetConstants(d3dctx, 0, 0, 0x141860300, 0x20)` and `(..., 0x141860500, 0x93)` in the pass
  executor 0x1408f1100 (0x1408f11a4 and 0x1408f11d4).
- Fillers:
  - **0x1408dd2f0** (main; called at 0x14089f945): `memcpy(Globals[0..3], [GFX+0x5e8]+0x1d4, 64)` at 0x1408dd839;
    Globals[4] and Globals[9] = eye.
  - **0x1408ddbc0** (per pass; called at 0x1408f1f3e): `memcpy(Globals[0..3], ctx+0xd30, 64)`; the eye comes from
    ctx+0xeac..0xeb4.
  - Also 0x1408dcc50, 0x1408dcfd0, 0x1408c5130 and 0x1408ddd60 write other rows.

## DrawFrame 0x14089f820 step by step [measured calls; roles inferred-static]
1. Read `[R+0x188c]`; QPC; ctx wrapper = 0x140f1a570(`[R+0x1f18]`), stored at R+0x1808.
2. 0x140f27460(ctx, 4).
3. Set render target `[R+0x2008]` and **clear it**; set render target `[R+0x1ea0]`.
4. `0x1408c54d0(R+0x8f0, 0, ctx)` resets the main context.
5. **`0x1408dfc10(R+0x8f0, [GFX+0x5e8])`** fills the main context from the snapshot.
6. **`0x1408dd2f0(GFX', R+0x8f0, 0)`** fills GlobalConstants; then `0x1408ddd60(.., ctx, 0)`;
   r12 = 0x1408c5000(..) (the UI/HUD object).
7. If `[R+0x20b3]` (scene enabled; the main loop sets it at 0x14027cca2):
   - **0x1408f5130** (earlier passes; b004 stack 0x8f51cc via 0x8f30fc; probably shadows / depth);
   - set render target `[R+0x1f90]`;
   - **0x1408f69f0** (main scene passes, 0x8f6ac9);
   - set render target `[R+0x1ff8]` or `[R+0x1fb8]` and clear;
   - **0x1408f6b60** (post passes, 0x8f6c52);
   - set render target `[R+0x2010]` or `[R+0x140]`;
   - **0x140895fe0(r12, ...)** (composite).
8. If `[R+0x100]`: 0x140f26600 (a copy/blit). Set render target `[R+0x2008]`; **0x1408f6d20**; set render target
   `[R+0x1ea0]`.
9. **0x14088fad0(r12, ctx)**: HUD/UI [hypothesis].
10. 0x140f1a3d0 (a stub, `ret`); **0x14089e200(R)** if `[R+0x124]==0`, then the countdown on `[R+0x124]`.
11. **0x1408fabf0, 0x1408faa90: double-buffer flips** (`idx = 1 - idx`, then that slot's list is processed under
    a lock).
12. Timing stats into `[R+0x2090]` and others.

Present is not in DrawFrame. It runs on the other thread through 0x14089a420 → 0x140f1a490.

## Split plan for true stereo [inferred-static; the ideas still need a live check]
- **Option A (closest to Hard Reset):** hook DrawFrame 0x14089f820 and per eye:
  1. Patch the snapshot `S = [GFX+0x5e8]` (= R+0x310) for the eye:
     - +0x54..0x93 camera world, with the eye at +0x84;
     - +0x194 View (eye offset applied);
     - +0x154 Proj (per-eye off-axis, keeping reversed infinite depth);
     - +0x1d4 = View x Proj.

     Save the original 0x400 bytes and restore them after the eye.
  2. Run the original DrawFrame for the eye. On the first (left) call, **no-op 0x1408fabf0, 0x1408faa90 and
     0x14089e200** (and optionally the HUD 0x14088fad0). Let the second call run everything.
  3. Copy the final target to that eye's swapchain image after each call. The final target is probably `[R+0x2008]`
     (DrawFrame clears it first and binds it again at the end; to confirm live).
- **Option B (finer):** call only steps 4-8 (the context fill, GlobalConstants fill and four pass groups) twice
  inside one DrawFrame. This needs the steps' calling conventions to be re-created; Option A is simpler.
- Patching the snapshot alone covers every pass's context and GlobalConstants, because all of them are rebuilt from
  `[GFX+0x5e8]` inside DrawFrame (0x1408dfc10 per context, 0x1408dd2f0 / 0x1408ddbc0 for b0).
- Culling was done once, on the game thread, with the centre camera. That is fine for small eye offsets
  [hypothesis].
- Instance data is slot-indexed by ctx+0xef0 and is the same for both eyes [inferred-static].

## Not found / open
- (C) The game-thread camera writer, i.e. who computes the camera object's +0x154 / +0x194 / +0x1d4 each frame:
  **not found yet**.
  - The six tanf callers are *consumers* (culling and visibility queries that read `[GFX+0x5e0]`+0x154/+0x194), not
    the projection builder: 0x140714f36 / 0x140715c00 / 0x140798332 call 0x140f818e0, 0x140f7e730 and 0x140f8d760.
  - 0x140fa0230 / 0x140fa04ce loop over a 0x44-byte array (light/DoF data).
  - 0x140865620 draws a debug frustum from `[GFX+0x5e0]`.
  - Option A does not need the writer, because it patches the copy.
- The roles of 0x1408f5130 / 0x1408f69f0 / 0x1408f6b60 / 0x1408f6d20 and 0x140895fe0 are inferred only from their
  order and the render targets around them.
- Which render target is the final image: check live.

## Scripts (staging)
`~/github-backups/staging/mad-max/work/`:
- `fn.py`: function listing.
- `pdata.py`: function bounds.
- `callers2.py`: direct callers.
- `ripref.py`: rip-relative references into a data range.
- `feat2.py`: functions that write given offsets.
- `scan5e0.py`: who reads `[GFX]+0x5e0`.
