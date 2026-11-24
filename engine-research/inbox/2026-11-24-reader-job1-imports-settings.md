# Mad Max (GOG) - reader job 1, part A: proxy DLL and settings/switches

Static reading of `C:\Workshop games\Mad Max\MadMax.exe` (GOG build, PE timestamp 1448958309 = 2015-12-01,
image base 0x140000000, no PDB). Nothing was launched. Tags: [measured] = read from the file today;
[inferred-static] = reasoning from what was read; [reported (source)] = someone else's record; [hypothesis].

## 1. Which DLL to proxy

Imports of MadMax.exe [measured, pefile]: WINHTTP, common64 (game-local Steam/Galaxy shim), XINPUT9_1_0
(XInputGetState/SetState), d3d11 (D3D11CreateDevice only), DINPUT8 (DirectInput8Create), dxgi
(CreateDXGIFactory1 only), d3d9 (D3DPERF_SetOptions only), USER32, SHELL32, WINMM (4 fns), WS2_32, GDI32,
OLEAUT32, ole32, ADVAPI32, KERNEL32, bink2w64, fmod_event64, fmodex64, MSVCP100, MSVCR100, SHLWAPI,
VERSION (3 fns), WSOCK32, SETUPAPI, HID. No delay imports.

Already in this PC's KnownDLLs (cannot be proxied from the game folder) [measured, registry]: advapi32,
gdi32, kernel32, ole32, OLEAUT32, Setupapi, SHELL32, SHLWAPI, user32, WS2_32.
Proxyable (not KnownDLLs, not shipped in the folder): dxgi, d3d11, d3d9, XINPUT9_1_0, DINPUT8, WINMM,
VERSION, WINHTTP, WSOCK32, HID. (dbghelp.dll ships IN the game folder, so it is not a proxy option.)

**Recommendation: `dxgi.dll`.** [inferred-static]
- The game calls CreateDXGIFactory1 directly, so a dxgi proxy is in the process from the first moment and sees
  the factory -> swap chain creation (what an OpenXR mod needs to wrap).
- It is the same proxy the Hard Reset VR mod uses on this PC, and the earlier Mad Max (Steam) attempt also ran
  on a dxgi.dll proxy [reported (control_profiles/profiles/mad-max.json: "Verified ... with our dxgi.dll
  proxy present", 2026-09-03..10, n=5+)].
- proxy-gen makes it directly: `python gen_proxy.py --dll dxgi --short madmax --arch x64 --out src`, then
  the llvm-mingw clang line in its README, then `verify_exports.py`. Its early-call trap
  (SetAppCompatStringPointer before DllMain) is already handled for 64-bit [reported (proxy-gen README)].
- Fallback with the smallest surface: `d3d9.dll` (the exe only uses D3DPERF_SetOptions - the anti-PIX call),
  or `version.dll` / `winmm.dll`. All three are proxy-gen-able by name (proxy-gen reads any System32 DLL's
  export table) [inferred-static; only dxgi/d3d9/d3d11 are in its self-test kinds].
- Note: `D3DPERF_SetOptions` is imported -> the game probably opts out of PIX capture [hypothesis]; a d3d9
  proxy could neuter that call if PIX captures are wanted.

## 2. Settings and switches

### Where settings live
- `settings.ini` BESIDE MadMax.exe, written on first run, read at start; edit with the game closed
  [reported (control_profiles mad-max.json config.settings_ini, verified-live 2026-09-30, Steam copy)].
  The exe holds the literal `settings.ini` [measured, file offset 0x124b558, VA 0x14124cf58; referenced via a
  pointer at 0x1416e23f8 used by functions 0x140620b30 and around 0x14062265b].
- Saves and a binary `Settings.sav` go to `Documents\WB Games\Mad Max\` (`\Saves\`, `Backup\`) [measured
  strings `\WB Games`, `\Mad Max`, `\Saves\`, `Backup\` (UTF-16)]. On this PC that folder already holds
  `Backup Saves\Settings.sav` (512 bytes, obfuscated binary, 2026-10-15) and GameSave02/03.sav from the
  earlier install [measured]. No registry key for the game was found under HKCU\Software [measured].
- The ini keys are built as `Section.Key`; the full list in the exe [measured, strings 0x1233e78-0x1234480]:
  - **Display.** Fullscreen, FullscreenWidth, FullscreenHeight, WindowedWidth, WindowedHeight, RefreshHertz,
    VSync, Gamma, HUDOpacity, Language, Subtitles, Tutorials, MissionObjective, StaticButtons, FloatingButtons
  - **Graphics.** MotionBlur, HQDof, Bloom, Heathaze, PostEffects, EdgeFade, FXAA, SSAO, Aniso, Decals,
    LodFactor, LandscapeDebris, PointLightSpecular, ShadowsQuality, ShadowsResolution, SoftParticles,
    TerrainParallax, TextureDetail, DynamicShadows, HQUpscale, VolumeFogQuality
  - **Audio.** Music, SFX, Dialog, Cutscenes, Driver, SpeakerSettings, Setup (there is NO master volume key)
  - **Hud.** HudHud, HudMiniMap, HudHealthBars, HudLootIcons, HudCombatPrompts, HudFuryMeter,
    HudEnemyHealthbars, HudMissionWaypointMarkers, HudMissionObjectiveNotifications, HudGeneralNotifications
  - **Input.** InvertAimingX/Y, MouseInvertAimingX/Y, MouseSensitivityX/Y, SensitivityYaw/Pitch,
    VibrationStrength, AlternateGamepadKeymap; **Game.** VehicleRollHelperDisabled;
    **Network.** DontShowWBIDFlowAgain; plus a `[KeyMapping]` block.
  - Likely file shape `[Display]` then `Fullscreen=0` etc. [inferred-static from the `KeyMapping.` prefix
    string and the earlier session's "Music=0, MotionBlur=0" edits]. Write it after the first run by editing
    the keys the game created, not by inventing a layout.

### Forcing 1280x720 windowed - command line [measured: the exe's own "Commandline Help" table, 0x119edb0]
```
MadMax.exe /windowed /widthW=1280 /heightW=720 /motionblur=0
```
Full help table (switch - text as in the exe):
`/fullscreen` Fullscreen mode; `/windowed` Windowed mode; `/borderless` Borderless windowed mode;
`/allowrotatedfullscreen`; `/width=n` `/height=n` (fullscreen/windowed); `/widthFS=n` `/heightFS=n`
(fullscreen); `/widthW=n` `/heightW=n` (windowed); `/refreshrate=n`; `/vsync=b`; `/aniso=n` (0-7);
`/shadows=n` (0-2); `/shadowres=n` (0-1); `/ssao=b`; `/plspec=b`; `/posteffects=b`; `/lodfactor=n` (0-4);
`/decals=n` (0-2); `/edgefade=b`; `/disablecrashdialog`; `/motionblur=b`; `/fxaa=b`; `/landscapedebris=b`;
`/dynamicshadows=n` (0-4); `/softparticles=b`; `/terrainparallax=b`; `/heathaze=b`.
Parsed but not in the help text: `failsafe`, `allowmultiple`, `disablerotatedfullscreen`, `-openautomate`
(benchmark mode, `benchmarks.bin`) [measured]. Whether a switch also gets saved into settings.ini is unknown
[hypothesis: it is a per-launch override]. Also set Display.Fullscreen=0, Display.WindowedWidth=1280,
Display.WindowedHeight=720 in settings.ini once it exists, as a belt-and-braces.

### Intro videos
- No skip-intro / no-movie switch exists in the help table or anywhere in the exe's strings [measured].
  Videos are `.bk2` (Bink 2) under `videos/` inside the archives [measured strings `videos/`, `.bk2`].
- The engine supports a loose-file override folder named `dropzone` (`%sdropzone`,
  `CResourceLoader::LoadDropzoneFile`, `GetAndCacheDropzoneFiles`, `__reparse_dropzone`) [measured]. A tiny
  replacement video at `dropzone\videos\<name>.bk2` would be the route [hypothesis; names not extracted, and
  it means writing into the game folder - the live session's call].
- The earlier session found the start is a ~40-80 s legal/logo screen with a spinner (loading), and a key
  press during it is swallowed; Enter at "PRESS ANY BUTTON" [reported (control_profiles KNOWN.md)].

### Volume
Audio.Music / Audio.SFX / Audio.Dialog / Audio.Cutscenes in settings.ini; no master. Music=0 mutes music
[reported (KNOWN.md, verified-live 2026-09-30)]. No audio command-line switch [measured].

### Blur and screen effects
| Effect | Switch | Source |
|---|---|---|
| Motion blur | `/motionblur=0`, Graphics.MotionBlur=0 | [measured]; works [reported KNOWN.md] |
| Depth of field | Graphics.HQDof (only the HQ variant); no plain DoF off switch | [measured]; HQDof=0 did NOT remove cockpit near blur [reported KNOWN.md] |
| All post effects | `/posteffects=0`, Graphics.PostEffects=0 | [measured]; what it covers (DoF? grain? tonemap?) unknown [hypothesis] |
| Edge fade | `/edgefade=0`, Graphics.EdgeFade | [measured] |
| Heat haze | `/heathaze=0`, Graphics.Heathaze | [measured] |
| Bloom | Graphics.Bloom | [measured] |
| FXAA | `/fxaa=0` | [measured] |
| Film grain, chromatic aberration, vignette, lens flare, lens dirt | no setting; they are baked-in post-shader permutations (`Dof_PG_CA_EF_FG_CF`, `DofBokeh_RH_CA_EF`... = CA chromatic aberration, EF edge fade, FG film grain) and textures `textures/filmgrain.ddsc`, `textures/system/lens_dirt.ddsc`, `textures/atmosphere/lensflare_dif.ddsc` | [measured strings]; overriding them via dropzone textures is possible [hypothesis] |
| Camera shake, camera DoF/blur/vignette | camera modifier classes `CCameraShakeModifier`, `CCameraDofModifier`, `CCameraDynamicFovDofModifier`, `CCameraMotionBlurModifier`, `CCameraVignetteModifier`; script calls `SetMotionBlurParams`, `SetDofParams`; no user switch | [measured strings]; a code hook would be needed [inferred-static] |
| Damage overlay | no obvious string | [measured: not found] |

### Console / debug / unlock
- The engine contains an **HTTP/JSON developer console** ("console commands: 'invoke', 'set', 'get',
  'variable_list', 'function_list'", `E_CONSOLE_VAR_*`, `application/json`, `Access-Control-Allow-Origin`,
  WS2_32 bind/listen/accept imported) and the `/invoke/<function>/<args>` URI form (example in the exe:
  `/invoke/mountvfs/editormount/http_filesystem/0/192.168.9.29/8001/subfolder`) [measured]. Whether the retail
  build starts the listener, and on which port, is NOT known [hypothesis]; it would be the richest route
  (variable_list would list every tweak). Worth a read-only `netstat -ano` check on the running process.
- Debug-looking functions present: `__specialcamera_debug`, `__specialcamera_set_transform`,
  `__specialcamera_input_enable/disable`, `__specialcamera_movie`, `__TeleportToCamera`,
  `TeleportPlayerWithLoad`, `AddDebugMenuItem`, `DebugSetTool`, `DebugSetPerk`, `UnlockMaxUpgrades`,
  `OneShotIntroductionAutoUnlockAll` [measured]; reachability from retail is unknown.
- Shipped no-code camera routes: Capture Mode (free camera, FOV slider 58-117 deg) and V = first-person cockpit
  in a car [reported (KNOWN.md, verified-live 2026-09-04/08)].
