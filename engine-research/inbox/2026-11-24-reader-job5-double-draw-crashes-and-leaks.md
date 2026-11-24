# Reader job 5 (+5b): crashes and state leaks with DrawFrame run twice (2026-11-24)

Static reading of MadMax.exe (GOG, base 0x140000000) and the three crash dumps (read in place, not changed).
Tags: [measured] = read from the file or dump bytes; [inferred-static] = my reading of the code; [hypothesis] = a guess still to be tested.
Addresses are full VAs. RVA = VA - 0x140000000.

## Short answers

1. **Crashes 1 and 2 (menu transitions, +0x8bda8d) are a GUI render item that the game has already emptied.** [measured]
   - Both dumps are identical: draw thread, read of address 0, `rcx = 0`.
   - The function is `CRenderBlockGui::GetSortKey` (0x1408bda50, vtable 0x1411d2f68 slot 0xc0; the dump's `rax` = that vtable). It reads `item->+0x18`, the GUI item's texture or material, and that pointer is NULL.
   - Path: GUI overlay step of DrawFrame (call at **0x14089fb0b**, `call 0x1408f6d20`) → CRenderPassGui::Execute → block loop.
   - Likely cause [hypothesis, strong]: GUI items belong to the game thread and are not copied for the draw. The game thread starts frame N+1 as soon as it kicks the draw thread. With two DrawFrames, the second GUI overlay runs about one full draw later, deep into the game's next frame. On a menu change the game has by then released those items.
   - **Smallest fix:** call the GUI overlay in one DrawFrame per frame only, the FIRST one, which runs at the same moment as in mono. To do that, NOP the 5-byte call at 0x14089fb0b during the second DrawFrame. The cost: menus and HUD appear in the first-drawn eye only, until the GUI gets its own VR layer.
2. **Crash 3 (gameplay, +0xf28a8a) is a NULL texture in the lights pass.** [measured]
   - `CRenderBlockLights` type-begin (0x1408bf680, vtable 0x14129a468 slot 0x80) passes `ctx+0xf60` to the texture-description wrapper 0x140f28a80. That pointer is NULL, so it faults at `[0+0x38]`.
   - Path: third pass group (call at **0x14089fa02**, `call 0x1408f6b60`).
   - `ctx+0xf60` is set per pass from a 3-slot texture ring on `X = *(void**)0x141715b80`: `X->ring[X+0x268]`, with the ring at X+0x248. The index advances once per game frame in the submit (0x1408a9eb1). The textures are rebuilt by a resize callback (0x1408f1220 → 0x1408dca90). [inferred-static]
   - I found no step inside DrawFrame that clears a slot. Best guess [hypothesis]: either it is the same game-thread-moves-on race as crashes 1 and 2, or a ring resize happened while the long double draw was running.
   - Check first: does anything in the mod change the game's render size or swapchain buffers while running (capture mode 2)?
3. **Visual leak (second eye darker, white patches, car shown twice): two concrete per-call state advances found.** Both read the frame time `dt = [R+0x188c]`, which DrawFrame loads into xmm8 at 0x14089f860 and passes to:
   - the composite **0x140895fe0** (post-processing; call at 0x14089fa73, `xmm1 = dt`);
   - the post or fade timer **0x14088fad0** (call at 0x14089fb39, `xmm1 = dt`; it accumulates fade values at +0x268 etc.).

   So every DrawFrame call moves the post-processing state forward by one frame of time. Eye 1 renders with state that eye 0 has just advanced and fed. [inferred-static]

   **Smallest test and fix:** write `[R+0x188c] = 0.0f` before the FIRST DrawFrame and restore it before the second. The first eye then moves no time-driven state forward; this covers both calls and anything else that reads dt. Also skip 0x14088fad0 in the first call (call at 0x14089fb39, 5 bytes) so fades advance once.

   If the second eye is still wrong: the remaining suspect is a "previous frame" history target inside the composite that eye 0 writes and eye 1 reads. A car ghost one eye-offset away fits a temporal blend reading eye 0's picture [hypothesis]. The fix would then be Option B (section C), which runs only the scene steps twice.

## A. Crashes 1 and 2: details

Exception thread = draw thread (b007 tid 19812, b010 tid 15040). Return addresses on the stack, newest first [measured]:

| return VA | meaning |
|---|---|
| (fault) 0x1408bda8d | `mov r8d,[rcx]` in CRenderBlockGui::GetSortKey 0x1408bda50; rcx = `[item+0x18]`, or `[[item+0x18]+0x18]` if `item+0xe2` bit 2 is set |
| 0x1408fd9d3 | block loop 0x1408fd7f0, `call [vtbl+0xc0]` (sort key) for each (item, block, key) entry of the pass's lists at `pass+0x1968` |
| 0x1408dde7c / 0x1408f11f3 / 0x1408f1f52 | pass executor chain (same as the job 2 stacks) |
| 0x1408f2295 | CRenderPassGui::Execute 0x1408f2100 (vtable 0x14129bcd0 slot 0) → 0x1408f1dd0 |
| 0x1408f6df1 | GUI overlay 0x1408f6d20: under the lock `[X+0xd0]` (X = `*(void**)0x141715b80`), walks the map at X+0xb0 and calls `Execute` on each CRenderPassGui |
| 0x14089fb10 | DrawFrame, after `call 0x1408f6d20` at 0x14089fb0b (render target `[R+0x2008]` set just before, at 0x14089faff) |
| proxy dxgi.dll+0x5dae (b007) / +0x6342 (b010) | your draw-loop wrapper; map these offsets with your linker map to see which DrawFrame (eye) it was |
| 0x1408a1ad5 | draw-thread loop 0x1408a1aa0 |

The values 0x14089fb9c and dxgi.dll+0x251f on the stack are stale slots, not live frames.

How GUI items reach the draw [inferred-static]:
- Game-thread GUI code (callers in 0x14021f4f0..0x140238686) queues `(item, CRenderBlockGui)` through 0x1408c9ce0 / 0x1408b42f0 into a queue at 0x1418570d0 (count at 0x1418600d4, at most 0x400).
- The game-thread submit 0x1408a9da0 calls **0x1408f7110** at 0x1408aa102, before it kicks the draw thread. That function takes the X+0xd0 lock, flips the GUI parity at 0x1418602a8, and copies the queued pointers into the CRenderPassGui lists. Only pointers are copied; the items stay owned by the GUI.
- Order in the submit: wait for the previous draw (0x1408a9df3) → camera copy 0x14076bd40 → finalize 0x140886c50 → publish → GUI flip 0x1408f7110 → kick (0x1408aa10f / 0x1408aa11a). The game thread then simulates frame N+1, including GUI and menu logic, while the draw thread draws frame N.
- The draw thread signals "done" only after the whole wrapper returns (0x1408a1ad9). So the game thread never waits for the GUI draw before changing GUI items. In mono this window is short, because the overlay is the last step of one draw. With two draws, the second overlay comes about one draw-time later.
- Why I think it is the second call: the first DrawFrame's overlay runs at the same point after the kick as in mono. b007 also crashed with no eye shift and no capture, which points to timing rather than camera data.

Fix options, smallest first:
1. GUI overlay only in the first DrawFrame: NOP `E8` at 0x14089fb0b while the second runs, and restore it afterwards (the same mechanism as your other skips). The second eye then has no HUD or menu.
2. Mono while menus are up. I did not find a reliable "menu open" flag in the time I had. A cheap proxy to try: watch whether the GUI item count copied by 0x1408f7110 (`[0x1418600d4]`, read before it resets to 0 at 0x1408f7233), or the CRenderPassGui map at X+0xb0, changes between frames, and drop to one draw for a few frames when it does. [hypothesis]
3. Later, for VR: draw the GUI once into its own target for a quad layer.

## B. Crash 3: details

b012 dump, draw thread tid 27656, fault at 0x140f28a8a `mov eax,[rdx+0x38]` with rdx = 0 (read 0x38) [measured]. Stack, newest first:
- 0x1408bf730: in 0x1408bf680 = `CRenderBlockLights` type-begin slot 0x80; `mov rdx,[rdi+0xf60]` with rdi = the pass context.
- 0x1408fd965: block loop, call [vtbl+0x80/0x88/0x90].
- 0x1408dde7c, 0x1408f11f3, 0x1408f1f52, 0x1408f6c52: pass group 0x1408f6b60.
- 0x14089fa07: DrawFrame, after `call 0x1408f6b60` at 0x14089fa02.
- The proxy wrapper, then 0x1408a1ad5.

Where `ctx+0xf60` comes from [inferred-static]:
- Each pass's setup 0x1408dcfd0 (called at 0x1408f1ee8 with `rcx = *(void**)0x141715b80`, `rdx = pass+0x1a10`) copies `X->[X+0x248 + 8*X->[+0x268]]` into ctx+0xf60. It copies `X+0x270` into ctx+0xf68 and ctx+0xf70.
- X+0x268 is advanced once per game frame in the submit (0x1408a9eb1, wraps at X+0x26c, which is 3). It is the same for both DrawFrame calls.
- The ring textures are rebuilt in 0x1408dca90 (loop over X+0x248..., `0x140f1e6f0`). That is reached only through the resize callback 0x1408f1220 (called through a pointer). They are released only at shutdown (0x1408fae50).
- So a NULL here means the slot was not (yet) rebuilt after a size change, or was touched outside DrawFrame. I could not settle which statically.
- Live check: log `X+0x248..0x258` and `X+0x268` every frame. If a slot goes 0 right before the crash, look for a resize: anything in the mod that resizes the game's buffers or calls ResizeBuffers.

## C. What DrawFrame keeps from one call to the next (job 5b)

DrawFrame 0x14089f820, R = rcx (= rbx), dc = `[R+0x1f18]` wrapper (rdi), dt = `[R+0x188c]` (xmm8). Steps in order, with what each would do on a second call:

| site | call | arguments | state across calls | twice OK? |
|---|---|---|---|---|
| 0x14089f86e | timer import (QueryPerformanceCounter-like) → [0x141854fd8] | - | timestamp only | yes |
| 0x14089f887 / 0x14089f899 | 0x140f1a570 (`return [rcx]`), 0x140f1a3c0 (`ret`) | dc | none | yes |
| 0x14089f8a6 | 0x140f27460(dc, 4) | | caches a state id at dc+0x8118 | yes |
| 0x14089f8b8 / 0x14089f8f2 / 0x14089f904 | set target `[R+0x2008]`, clear (0x140f263b0, colour (1,1,1,0) at rbp-0x40), set `[R+0x1ea0]` | | none | yes |
| 0x14089f915 | 0x1408c54d0(R+0x8f0, 0, dc) | | context begin | yes [inferred] |
| 0x14089f92f | **0x1408dfc10(R+0x8f0, [GFX+0x5e8])** ctx fill from snapshot S | rdx = `*(*(void**)0x141715f90 + 0x5e8)` | none (re-reads S) | yes |
| 0x14089f945 | 0x1408dd2f0(`*(void**)0x141715b80`, R+0x8f0, 0) GlobalConstants | | mirrors 0x141860300/500 rewritten | yes |
| 0x14089f957 | 0x1408ddd60(X, dc, 0) | | | yes [inferred] |
| 0x14089f963 | 0x1408c5000(X) → r12 (post-processing object, used by the composite and 0x14088fad0) | | getter | yes |
| 0x14089f96b | skip the scene if `[R+0x20b3]` = 0 | | | |
| 0x14089f987 | **pass group 1** 0x1408f5130(X) | rcx = X | per-pass lists; ring slot X+0x268 is per game frame | yes [inferred] |
| 0x14089f999 | set target `[R+0x1f90]` | | | |
| 0x14089f9a5 | **pass group 2** 0x1408f69f0(X) | rcx = X | | yes [inferred] |
| 0x14089f9c9 / 0x14089f9f6 | set target `[R+0x1ff8]` or `[R+0x1fb8]` (by `[R+0x2100]`), clear | | | |
| 0x14089fa02 | **pass group 3** 0x1408f6b60(X) (lights; crash 3) | rcx = X | | yes [inferred] |
| 0x14089fa27 | set target rsi = `[R+0x2010]` (or `[R+0x140]` when `[R+0x124]` = 0) | | | |
| 0x14089fa73 | **composite 0x140895fe0(r12, dt, rsi, r9 = [R+0x1fe8] or [R+0x1fd8], [rsp+0x20] = [R+0x1fc8], [rsp+0x28] = [R+0x1fa8], [rsp+0x30] = [R+0x1f30])** | xmm1 = dt | **time-driven post-processing state advanced by dt per call** (exposure or adaptation suspected, plus any history) | **no** |
| 0x14089faed | 0x140f26600(dc, ...) when `[R+0x100]` != 0 and `[R+0x124]` = 0 | | | |
| 0x14089fb0b | **GUI overlay 0x1408f6d20(X)** onto `[R+0x2008]` | rcx = `*(void**)0x141715b80` | reads game-owned GUI items (crashes 1 and 2) | **no (timing)** |
| 0x14089fb39 | **0x14088fad0(r12, dt, dc)** fade timers (+0x240..+0x270 accumulators) | xmm1 = dt | advanced by dt per call | **no** |
| 0x14089fb45 | 0x140f1a3d0 (`ret`) | | none | yes |
| 0x14089fb70 | 0x14089e200(R) only when `[R+0x124]` = 0 (capture countdown) | | | already skipped |
| 0x14089fb97 / 0x14089fb9c | FlipA 0x1408fabf0 / FlipB 0x1408faa90 (deferred-release lists, `idx = 1 - idx` at 0x1418600e4 / 0x1418600e8) | | | already skipped |

Other per-frame state, all advanced on the GAME thread and therefore the same for both calls [inferred-static]:
- Frame counter N at 0x1416edc08 (incremented at 0x1408a9e5e).
- Game-side write slot `(N+1)%3` at 0x141854ef0; render slot `N%3` at 0x1416edc10; previous render slot at 0x141854ef4.
- The ring index X+0x268.

These do not break with two draws. They do mean any per-frame target written in DrawFrame keeps only the last eye's contents into the next frame.

Not covered (no time): the internals of the composite 0x140895fe0 (which targets it swaps or keeps as history) and the per-call constant ring allocators inside the D3D wrapper (0x140f24742 Map wrapper area). Option B below removes the composite and time questions without needing those internals.

### Option B (scene twice inside ONE DrawFrame): what to re-issue

Run the frame normally, but between the ctx fill and the composite, re-run the scene steps for the second eye. Registers at those sites [measured]:
- `0x1408dfc10(rcx = R+0x8f0, rdx = S)`, with S already shifted for the eye
- `0x1408dd2f0(rcx = X, rdx = R+0x8f0, r8 = 0)`
- `0x1408ddd60(rcx = X, rdx = dc, r8 = 0)`
- set target `[R+0x1ea0]`: `0x140f26190(dc, [R+0x1ea0], 0)`
- `0x1408f5130(X)`
- `0x140f26190(dc, [R+0x1f90], 0)`
- `0x1408f69f0(X)`
- `0x140f26190(dc, [R+0x2100] ? [R+0x1ff8] : [R+0x1fb8], 1)` plus the clear `0x140f263b0(dc, 0x3c, &(1,1,1,0), 0.0f, [rsp+0x20] = 0)`
- `0x1408f6b60(X)`

Here X = `*(void**)0x141715b80` and dc = `[R+0x1f18]`.

Then copy the scene result for that eye. Run the composite once per eye with dt = 0 on the first eye. Run the GUI, fade and flips once.

The capture point per eye is after the composite: its target is rsi = `[R+0x2010]`.

## Suggested bisect order for the live lane

1. Draw both eyes with shift 0. If the second eye still differs from the first, the cause is state leaking between calls, not the camera.
2. Set dt = 0 for the first call (`[R+0x188c]`, float) and skip 0x14088fad0 in the first call (site 0x14089fb39). If darker lighting and the double car go away, this is the fix.
3. Skip the GUI overlay (site 0x14089fb0b) in the second call. Crashes 1 and 2 should stop on menu transitions.
4. Swap the eye order. If the image that is now drawn second is wrong, the problem belongs to "the second call", not to "the right eye".

## Staging scripts added (~/github-backups/staging/mad-max/work/)

- mdmp.py: minidump reader (exception, registers, module-tagged stack scan)
- tree.py: call-tree pattern scan
- f_drawframe.txt: full DrawFrame disassembly
- refs_b80.txt: references to 0x141715b80
