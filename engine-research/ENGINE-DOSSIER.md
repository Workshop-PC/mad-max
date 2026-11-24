# mad-max: engine dossier

Every claim carries a tag saying how well it is known: [verified-live YYYY-MM-DD, n=K], [measured YYYY-MM-DD],
[verified-numerically YYYY-MM-DD, n=K], [compile-verified YYYY-MM-DD], [inferred-static], [reported],
[hypothesis], [disproved YYYY-MM-DD]. Untagged means [hypothesis].

The reader's full drops stay word for word in `inbox/` (named by date); this page holds what each one established
and what the live sessions checked.

## 1. What it is

- **Mad Max** (2015, Avalanche Studios, Apex engine), **GOG copy**, `MadMax.exe` 64-bit, PE timestamp 2015-12-01,
  image base 0x140000000, **no PDB**. D3D11. [measured 2026-11-24]
- Started from its own folder with no launcher; GOG Galaxy is not needed. Must be started **detached** (PowerShell
  `Start-Process`): a bash background job is killed when the shell command ends, which looked like the game quitting
  by itself. [verified-live 2026-11-24, n=6]
- The GOG installer crashed at its very end (Inno Setup `c000041d`, twice), after every file was written; the game
  files are complete (39 archive pairs, 32 GB) and every runtime DLL it needs is present. [measured 2026-11-24]
- An earlier attempt (Sept-Oct 2026, Steam copy, another estate; source not on this PC) used a `dxgi.dll` proxy and
  shifted the camera inside the frame constants ("GlobalConstants slot 9"); that is not two renders per frame.
  [reported (control_profiles/profiles/mad-max.json)]

## 2. How it is built

- Imports d3d11 (`D3D11CreateDevice` only), dxgi (`CreateDXGIFactory1` only), d3d9 (`D3DPERF_SetOptions` only,
  probably the anti-PIX call), XINPUT9_1_0, DINPUT8. [measured 2026-11-24, reader job 1]
- Swapchain: 1280x720, format 29 (R8G8B8A8_UNORM_SRGB), 3 buffers, windowed, DISCARD; Present with sync 1.
  [measured 2026-11-24, b002 log]
- The engine has an HTTP/JSON developer console (`invoke`, `set`, `get`, `variable_list`), but the retail game
  opens **no network sockets** in gameplay, so it is not listening. [strings: measured; no sockets: measured
  2026-11-24]
- A loose-file override folder `dropzone` exists in the resource loader. [measured strings; use untested]
- **Three render-side threads:** the game's Present runs on one thread; **every draw and every constant-buffer write
  (~2000 Map calls a frame in gameplay) runs on one other thread, through the immediate context** (no deferred
  contexts in use). The engine does not name its threads to Windows. [measured 2026-11-24, b003/b004 probe]
- **Frame constants (VS b0, 512 bytes, `GlobalConstants`):** `Globals[0..3]` = world->clip ViewProjection, row-vector
  form, **reversed infinite depth** (clip z = near = 0.1 constant, w = view depth); `Globals[4].xyz` = `Globals[9].xyz`
  = eye position; **y is up** (e.g. eye at 1840, 483, 6225). Vertical scale 1.57-2.09 seen (the game changes FOV).
  [measured 2026-11-24, b003/b004; layout from the shader bundle: reader job 1]
- **Most geometry ignores the frame ViewProjection:** each render block writes its own premultiplied
  `WorldViewProj` per draw (b1 `cbInstanceConsts`, or b3 rows 0-3 for skinned meshes). So shifting the frame constants
  cannot give true stereo; the view the blocks read must change per eye. [measured shader bundle, reader job 1;
  writers measured live b004]
- **Draw-thread call chain (return addresses, RVAs):** thread root `0x8a1ad5` -> per-frame draw function (returns
  `0x89f98c` / `0x89f9aa` / `0x89fa07`) -> pass executors (`0x8f6ac9` main scene, `0x8f30fc`->`0x8f51cc`, `0x8f6c52`)
  -> `0x8f1f52` -> `0x8f11f3` -> `0x8fdab4` (one render block) -> constant writers `0x8d6c50`/`0x8d6c28`
  (GeneralMM-type blocks), `0x77e569`/`0x77e6ff` via `0x76de02`, `0x64408c`, `0x8e7633` -> the engine's Map wrapper
  `0xf24742`/`0xf247f2` (callers `0xf277a8`/`0xf27728`/`0xf2782a`). [measured 2026-11-24, b004, n=2 reports]

- **The game's D3D11 device is created with flags 0 and is NOT multithread-protected.** Any D3D11 call from
  another thread (our capture, our OpenXR copies) while the draw thread works hung the game (b005, b008, b009).
  `ID3D10Multithread::SetMultithreadProtected(TRUE)` on the game's device (mmvr `mt_protect=1`) fixed every hang.
  [measured 2026-11-24, b010, n=3 runs]
- **Per-frame draw:** the draw thread loop `0x8a1aa0` calls DrawFrame(R) (RVA `0x89f820`) at `0x8a1ad0`, with
  `R = *(void**)0x141715b50`. Inside it, three calls run once per frame and must not run twice: `0x89fb70` ->
  `0x89e200` (countdown), `0x89fb97` -> `0x8fabf0` and `0x89fb9c` -> `0x8faa90` (buffer flips). [measured static
  reader job 2; verified-live b007-b012: two DrawFrame calls per frame draw two pictures]
- **Camera snapshot S** = `[GFX+0x5e8]`, `GFX = *(void**)(base+0x1715f90)` (S = R+0x310). Layout: CamWorld +0x54 (row 0
  right, eye position +0x84), Proj +0x154, View +0x194, ViewProj +0x1d4; Prev* +0x14/+0x214/+0x254/+0x294 (feed motion
  blur and velocity only); base FOV +0x598, render FOV +0x59c, near/far +0x5a8/+0x5ac. Row vectors; view space x
  right, y up, looking down -z (same as OpenXR). The per-draw context is filled from S by `0x8dfc10`
  (WorldViewProj = World x ctx+0xd70, camera-relative; eye at ctx+0xee0). [measured static reader jobs 2-3;
  writing S per eye verified-live b010-b012]
- **Projection:** 9 routines rebuild a symmetric projection from FOV/aspect (`0x9ee7d0`); an off-axis per-eye
  projection written into S+0x154 is used as written. [static: reader job 3; live: b012]
- **Running DrawFrame twice is not clean:** the second eye shows leaked state (darker, white patches, the car twice)
  and the game crashes, c0000005 at `+0x8bda8d` on menu changes (b007, b010) and at `+0xf28a8a` in gameplay
  (b012, ~5.5 min). [measured 2026-11-24; cause: under study, reader job 5]
- **Camera writer** `0x140878270` writes the active camera ([GFX+0x5e0] +0x94/+0xd4); camera system
  `*(void**)0x141715ff8`; per-camera finisher `0x1408926f0` via `0x14089a1f0`. Player character =
  `*(*(*(void**)0x141715fb8+0x37a8)+0x20)`, CCharacter+0x1d8 = world 4x4 (position +0x208). Bone matrix
  `0x140108e30(char, hash, out[16])`: "Head" 0xa877d9cc, "Camera" 0xb5adaf2e. [inferred-static, reader job 4]
- **GUI overlay:** DrawFrame calls it at `0x14089fb0b` (-> `0x8f6d20`). GUI items belong to the game thread, which
  frees them on menu changes, so a second call crashes (`CRenderBlockGui::GetSortKey` 0x8bda50 reads a null texture).
  Skipping that call in the second draw stopped the menu crash. [static: reader job 5; live: b013, b014]
- **Projection is rebuilt, not only read:** the context fill copies S (Proj, View, ViewProj, Prev*, FOV +0x59c,
  near/far) on every call, but nine callers of the symmetric builder `0x1409ee7d0` rebuild a projection from FOV,
  aspect and near (post stages 0x8934a0 / 0x894080 / 0x894840; passes 0x8e9c31, 0x8eaca0, 0x8eb160, 0x8ec380,
  0x8ed408, 0x8efcc3). An eye projection written only to S+0x154 leaves the lighting out of line (dark ground, cyan
  patches). Shadow cascades and special views read per-frame camera records at [R+0x308] (frame mod 3) that the
  game thread fills. [static: reader job 6; live: b013]
- **Frame time:** DrawFrame passes dt [R+0x188c] to the composite 0x895fe0 and the fade timer 0x88fad0; the
  composite keeps no history the next call reads; the exposure ring advances on the game thread. [inferred-static,
  reader jobs 5-6]
- The HUD is probably the `0x8f6d20` pass list; `0x88fad0` is a fade controller, not the HUD. [inferred-static, job 3]

## 3. Where things are

| What | Where | Tag |
| --- | --- | --- |
| `settings.ini` name string | file 0x124b558 (VA 0x14124cf58) | measured 2026-11-24 |
| Command-line help table | 0x119edb0 | measured 2026-11-24 |

| Device creation / `D3D11CreateDevice` | FUN 0x140f254b0 / call 0x140f25763 | measured (reader job 1) |
| Swap chain creation / `CreateSwapChain` | FUN 0x140f20f20 / call 0x140f2109c | measured (reader job 1) |
| Present wrapper (called per frame from 0x1408a9da0) | 0x140f1a490 | inferred-static (reader job 1) |
| Camera classes (vtables) | CCameraControlManager 0x1412508e0, CCameraDirector 0x141251280, CCameraObject 0x141261d68 | measured RTTI |
| Draw-thread chain | see section 2 | measured live b004 |

## 4. Settings and switches

- **Window:** `/windowed /widthW=1280 /heightW=720` gives a 1280x720 client on an unchanged 1920x1080 screen.
  [verified-live 2026-11-24, n=4] Other switches: `/fullscreen`, `/borderless`, `/width= /height=`, `/vsync=b`,
  `/refreshrate=n`, `/disablecrashdialog`, `/fxaa=b`, `/ssao=b`, `/shadows=n` ... (full table in the reader's drop).
- **Effects off for VR, on the same command line:** `/motionblur=0 /posteffects=0 /heathaze=0 /edgefade=0`. Picture
  looked normal with them. What `/posteffects=0` covers (DoF? grain?) is not checked yet. [switches measured;
  effect: hypothesis]
- **No switch** for depth of field (only `Graphics.HQDof`, which did not remove the cockpit near blur), film grain,
  chromatic aberration, vignette, lens flare/dirt, screen shake: they are shader permutations, textures and camera
  modifier classes (`CCameraShakeModifier`, `CCameraDofModifier`, `CCameraVignetteModifier`...). [measured strings]
- **Settings file:** the GOG copy writes no `settings.ini`; its settings live in `Documents\WB Games\Mad Max\Saves\
  Settings.sav` (binary, obfuscated). The exe still reads `settings.ini` beside it if present (keys: Display.*,
  Graphics.*, Audio.Music/SFX/Dialog/Cutscenes, Hud.*, Input.*). [measured 2026-11-24]
- **Intro videos:** no skip switch; Bink `.bk2` under `videos/` in the archives. [measured]
- **Save:** `Backup Saves\GameSave03.sav` copied into `Saves\` resumes in the car outside a camp. [verified-live
  2026-11-24]
- **Unlock all:** no reachable route yet. Functions `UnlockMaxUpgrades`, `OneShotIntroductionAutoUnlockAll`,
  `DebugSetPerk` exist; the console that would call them is not listening. [measured strings]

## 5. Dead ends

- The engine's HTTP console as a control route: not listening in retail (no sockets). [measured 2026-11-24]
- Capturing each eye's picture on the draw thread (b008): hangs, because of the unprotected device (above). Mode 2
  (copy to private textures on the draw thread, hand over at Present) works once protection is on. [measured]
- The OpenXR Simulator MCP `capture_screenshot` times out on this simulator version; staging `tools/simshot.py`
  writes the request file directly. [measured 2026-11-24]
- A debugger attach (ghidrust) leaves the game as a zombie process that holds dxgi.dll until the server exits.
  [measured 2026-11-24]
