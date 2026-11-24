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
