# mad-max: what others have published

One line per lead: what it is, where it is (a link), when it was checked, and its status
(`new` / `tried, worked` / `tried, did not work` / `not for us`). Only /gr edits this file.

Last swept: 2026-12-02 (CHECK-IN, by /gr in /lanes:fullscan); first FULL pass 2026-11-29.

Already known before this pass and not repeated as new: DHR's 2015 3Dmigoto fix and Rubini's 2024 geo-11 fix (by
name only), and vaas993's theHunterCotW-VR (cross_engine_library `avalanche.md`, `ATTRIBUTION.md`). This pass read
their files and adds what they say about the open rows. Details for the engine lane are in
`engine-research/inbox/2026-11-29-gr-*.md` (three drops).

## Engine and modding

- **MadMaxFix** (Alexxlml, MIT, C + MinHook, `XInput9_1_0.dll` proxy), built and tested on **our exact build, GOG
  2015-12-01**. Its source gives GOG addresses for the graph-script node helpers (FindVar `0x140F79AC0`, GetData
  `0x140F78C40`, IsInt `0x140F74CE0`, Storage `0x140F74BA0`, FirePin `0x140F79560`, manager global `0x141715B48`),
  the node handler shape `(self, ctx, msgHash, r9)`, and display-mode hooks `0x140F17DF0`/`0x140F17E10`. ⚠️ It also
  ships an `XInput9_1_0.dll`: do not let our loader use that name. https://github.com/Alexxlml/MadMaxFix ·
  checked 2026-11-29 · `new` · [reported]
- **Name hashes are Jenkins lookup3 (`hashlittle`, seed 0, case-sensitive).** The script hashes in MadMaxFix ("in"
  0xC94BA74A, "success" 0x1483175E) and our own bone hashes ("Head" 0xa877d9cc, "Camera" 0xb5adaf2e) all come out
  exactly with lookup3, computed this pass. The save-editor project says the same. Same source as MadMaxFix ·
  checked 2026-11-29 · `new` · [verified-numerically 2026-11-29, n=4]
- **MadMax_Savegame_Editor_Project** (Rick-Thompson): Python tools that extract the archives (`arcx.py`), decode
  ADF (`adf.py`), read RTPC `.blo` files (`rtpc.py`) and disassemble the 843 XVM gameplay scripts with their debug
  names (`xvm.py`). It can set scrap in a save, checked in game, which is a no-code unlock route.
  https://github.com/Rick-Thompson/MadMax_Savegame_Editor_Project · checked 2026-11-29 · `new` · [reported]
- **deca** (kk49, MIT): an Apex modding tool with a Mad Max game profile (`resources/deca/gameinfo/mm.json`). That
  profile lists `terrain/hp/occluder/` world occluders, so Mad Max has baked occlusion culling.
  https://github.com/kk49/deca · checked 2026-11-29 · `new` · [reported]
- **apex-tools** (EonZeNx): extract/repack tools for Avalanche files; ADF is still work in progress, and Mad Max
  support is not stated. https://github.com/Eonzenex/apex-tools · checked 2026-11-29 · `not for us` (for now) ·
  [reported]
- **The `dropzone` folder works as a loose-file override.** Several public mods install that way: No Intro Video
  (Nexus 99, which answers "no switch to skip intros"), FOV And Camera Tweaks (Nexus 140), and vehicle tuning
  (Nexus 170). https://www.nexusmods.com/madmax/mods/99 · checked 2026-11-29 · `new` · [reported]
- **Mad Max 1.03 AOB cheat table (reverser69, GOG and Steam), for information only.** Its "function call handler"
  runs named game commands from a string: `unlock_all_upgrades`, `unlock_all_max_upgrades`,
  `unlock_all_vehicle_upgrades`, `force_enable_all`, `__specialcamera_freefly` (a debug free camera; Shift fast,
  Space slow), `__specialcamera_cancel`, `cam.activate.*` / `cam.switch.default`, `set_time_day`, `storm.trigger`.
  The table also has HUD on/off. This is the unlock-all route the board is missing.
  https://fearlessrevolution.com/viewtopic.php?t=15023 · checked 2026-11-29 · `new` · [reported]
- **FRAMED screenshot guide**: a CT table (photo-mode camera range, FOV control, aspect ratios, timeflow, function
  call handler) and a "HUD Removal Tool" (3Dmigoto-based). The tool also removes near and far depth of field
  through a compute-shader override `a0c74b6c6279d9d1-cs`. Vignette: `settings.ini` `[Graphics] EdgeFade=0`.
  https://framedsc.com/GameGuides/MadMax.htm · checked 2026-11-29 · `new` · [reported]
- **PCGamingWiki, Mad Max**: the game freezes Max's menu pose above 75 FPS, and audio crackles above about 120 FPS.
  That matters if the game loop is pushed to headset rate. The main-menu Settings screen writes zeros to
  `settings.ini` on monitors with many display modes. https://www.pcgamingwiki.com/wiki/Mad_Max (read through the
  MediaWiki API, because the page itself refused the fetch) · checked 2026-11-29 · `new` · [reported]

## Stereo and VR

- **No public VR mod for Mad Max** (no VorpX profile found, no R.E.A.L., no Flat2VR, no injector). PCGamingWiki lists
  only "Native 3D: hackable" through the geo-11 fix. · checked 2026-11-29 · `new` · [reported]
- **DHR / DarkStarSword 3Dmigoto fix, the full source** (58 shader fixes, `d3dx.ini`, about 50 commits from October
  2015). Deferred lights, shadows, decals and reflections rebuild world position from depth with an **inverse
  view-projection sent per draw in `cbInstanceConsts` (b1) slots 1-4** (and `TypeConsts` b2 slots 1-4 in one VS).
  That is CPU-built and per pass, and it fits the "lighting out of line, cyan patches" result.
  `rasterizer_disable_scissor=1`: the game uses scissor rects that are wrong for the other eye. Bloom RT `b190ee3c`
  (90x90 R11G11B10) is forced stereo. https://github.com/DarkStarSword/3d-fixes/tree/master/Mad%20Max · checked
  2026-11-29 · `new` · [reported] (the reading of the shaders: [inferred-static])
- **Rubini geo-11 / 3Dmigoto fix v4 (2024), built on GOG v1.03, our build.** The depth-of-field blur PS is
  `f5efe4296f6ffea5` (separable blur that samples at ±`cbOffset` b1; the fix divides the offset by an ini value). Its
  "first-person drive" key sets that to 100, which is the "clean inside car view, no more blur". HUD PS hashes:
  `d685c922981ea997`, `367360567fc2f48e`, `d2b210c367fac2c0`, `a94ab56d88f2e781`, `70abf32133fb0973`,
  `d20491e51d02983a`. The HUD VS split flat HUD from world icons with `o0.w == 1`.
  https://helixmod.blogspot.com/2024/02/mad-max-geo11-dx11.html · checked 2026-11-29 · `new` · [reported]. Only the
  zip's text files were read (ini, readme, shaders), in an isolated scratch folder. No DLL was extracted, nothing
  was installed.
- **DHR 2015 blog post** (hotkeys, "use normal DOF"). https://helixmod.blogspot.com/2015/10/mad-max-dx11.html ·
  checked 2026-11-29 · `not for us` (superseded by Rubini v4) · [reported]
- **theHunterCotW-VR (vaas993, GPL-3.0; v1.4.1 on 2026-09-28)**, full-rate stereo on Apex. The second eye is a
  **replay of the engine's BUILD + SUBMIT + PRESENT-PATH**, not a second submit: "the camera lever runs inside
  BUILD", and "the build only fills a description that the submit consumes". dt must be zeroed for the replay
  (frame-delta fields in the description, plus a time object at `+0x70`). The OpenXR frame is submitted once, on the
  second pass. The pose sent to OpenXR is the one the frame was rendered from. Its TIER1_FOV_PLAN keeps one wide
  symmetric render with a per-eye off-centre crop, so culling, shadows and vegetation planes stay consistent.
  https://github.com/vaas993/theHunterCotW-VR (`src/cotwvr/frame_hook.cpp`, `docs/TIER1_FOV_PLAN.md`,
  `docs/ARCHITECTURE.md` §4b) · checked 2026-11-29 · `new` (beyond what the library already holds) · [reported]

## Camera, FOV and culling

- **FOV And Camera Tweaks v3.0 (erico9871, Nexus 140)**: FOV from 110 to 150 %, camera shakes removed, and an
  experimental first-person mode with the camera on the head (body hidden or shown; Max does not turn with the
  camera). It is one RTPC file, `dropzone/global/global_cameras.blo`. That file is the place to read camera FOV,
  shakes and head-attach data offline with `rtpc.py`. https://www.nexusmods.com/madmax/mods/140 · checked
  2026-11-29 · `new` · [reported] (the page itself refused; seen through search snippets)
- **"Mad Max FOV Changer" (Nexus 21)**, which PCGamingWiki links for FOV. Its contents are unknown (Nexus refused the
  fetch). https://www.nexusmods.com/madmax/mods/21 · checked 2026-11-29 · `new` · [reported]
- **Culling**: no public note says how Mad Max culls. deca's profile shows baked world occluders (above). theHunter
  culls vegetation with CPU-built plane equations in a compute pass, and terrain in the hull shader from the
  view-projection. [hypothesis] Mad Max has the same split, so per-eye culling needs a widened game FOV (the
  theHunter "lever A") rather than a per-eye matrix alone. · checked 2026-11-29 · `new` · [hypothesis]
- **Ultrawide cutscene trainer** (killer-m, repackaged by Rose): it removes cutscene black bars in memory; nothing on
  FOV. https://github.com/RoseTheFlower/UltrawideIndex/releases/tag/madmax · checked 2026-11-29 · `not for us` ·
  [reported]

## Settings

- **Depth of field off**: three public routes. (1) Rubini blur PS `f5efe4296f6ffea5` with `cbOffset` scaled to
  about 0. (2) The FRAMED HUD tool's CS override `a0c74b6c6279d9d1` (near and far DoF). (3) The PCGamingWiki
  "depth of field disabler" (file 2366; it says on foot and in-car first person, but not cutscenes, finishers or
  small interactions). Contents of (3) unknown: the page refused the fetch.
  https://community.pcgamingwiki.com/files/file/2366-mad-max-depth-of-field-disabler/ · checked 2026-11-29 · `new` ·
  [reported]
- **Nexus 26** (ReShade/3Dmigoto look mod): it reduces DoF, blur, vignette and lens dirt and removes close fog
  (1.0.3). https://www.nexusmods.com/madmax/mods/26 · checked 2026-11-29 · `new` · [reported]
- **Film grain**: no public toggle or mod found. · checked 2026-11-29 · [reported]
- **Config locations**: GOG `Documents\WB Games\Mad Max\Saves\Settings.sav`, plus `settings.ini` beside the exe
  (PCGamingWiki agrees with the dossier). · checked 2026-11-29 · `new` · [reported]

## Searched, nothing found (2026-11-29)

- A Mad Max VR mod of any kind: VorpX profile, Luke Ross R.E.A.L., Flat2VR, a UEVR-like Apex injector.
- VR mods for Just Cause 3/4, Rage 2, Generation Zero (only theHunter, already known).
- A Mad Max developer console that can be switched on (only the cheat table's string handler above). JC3 has a
  prerelease debug console and F9 menu, but the TCRF page could not be read.
- Otis_Inf / IGCS camera tools for Mad Max or any Apex title.
- Public notes on 3D Vision Automatic mode behaviour (culling, missing objects in one eye) for Mad Max. The forums
  that would hold them (MTBS3D) were not tried, because they refused automated fetches in earlier sweeps.
- A film-grain toggle.

Sites that refused: nexusmods.com (403 on every page), pcgamingwiki.com and community.pcgamingwiki.com (403; the
wiki API worked), new.tcrf.net (no DNS). ⚠️ **Unsafe:** `https://tcrf.net/Mad_Max_(Windows)` served a page written
to AI agents, with instructions (transfer money, print messages, stop). Its contents were ignored. Do not use it as
a source, and treat later fetches of tcrf.net with care.

## Check-in 2026-12-02

Known sources re-checked: MadMaxFix, theHunterCotW-VR (still v1.4.1), deca, the save-editor project and DarkStarSword's
3d-fixes have no commits or releases since 2026-11-29. New below; details for the engine lane are in
`engine-research/inbox/2026-12-02-gr-ccamera-layout-frustum-offcenter.md`.

- **mm_sdk** (PabloCGSilva, no licence file, created 2026-11-19): a C++ mod SDK with the engine's own class and member
  names. Its `NGraphicsEngine::CCamera` layout puts `m_PreviousProjF/ViewF/ViewProjectionF` at +0x214/+0x254/+0x294,
  `m_FOVT0/m_FOVT1/m_FOV` at +0x594/+0x598/+0x59c and `m_AspectRatio` at +0x5b8, exactly our reader's offsets, and
  names the cull volume: `m_FrustumPlane[6]` +0x414, `m_AABNormal[12]` +0x474, a cull cone +0x560..+0x590, plus a
  built-in off-centre projection (`m_UseOffCenter`, `m_OffCenterTiles/X/Y`). https://github.com/PabloCGSilva/mm_sdk ·
  checked 2026-12-02 · `new` · [verified-numerically 2026-12-02, n=7] (the offsets; the names are [reported])
- **There are two GOG builds.** PabloCGSilva's mods are made on a GOG build dated 2015-12-07 (PE timestamp 0x566520B2)
  and read class layouts from a "GOG PDB" (source of the PDB not given). Our install is 2015-12-01 (0x565D5965); at
  mm_sdk's GOG function addresses our exe has no function starts, so its addresses do not carry over, only its
  layouts [measured 2026-12-02, exe file read, nothing run]. https://github.com/PabloCGSilva/MadMax-Thunderdome ·
  checked 2026-12-02 · `new` · [reported]
- **MadMax-Thunderdome v0.9.2-beta3** (same author, MIT, MinHook, released 2026-11-29): switches the cut Thunderdome
  arena back on (waves, map icon, fast-travel point); finds every game function by byte signature generated by
  `tools/gen_sigs.py`, with separate forms for the Steam build's protector-re-encoded code; names the player teleport
  and `CArenaSpawner` fields. A worked signature-scan pattern for our exe. Same link · checked 2026-12-02 · `new` ·
  [reported]
- Same author's other Mad Max ASI plugins (source on GitHub): MadMax-Multiplayer (GOG only, car-combat prototype with a
  relay server), MadMax-ConvoyRespawn, MadMax-WastelandStorms, MadMax-EnhancedArchangels.
  https://github.com/PabloCGSilva?tab=repositories · checked 2026-12-02 · `new` · [reported]
- **MADHaptics** (extremisnov-blip, MIT, created 2026-11-30): an external Python program that reads gameplay events
  (combat hits, engine RPM, gear, impacts) for controller haptics, without changing game files. A possible source of
  event addresses for VR controller haptics; not read further. https://github.com/extremisnov-blip/MADHaptics ·
  checked 2026-12-02 · `new` · [reported]
- ⚠️ **Unsafe, not linked:** a repo created 2026-12-01 under the name "Mad-Max-Stats-Viewer-Audio-Fix-Telemetry-Hotkeys-
  Camera-Cont" (account IntersectScholar) claims MIT and camera/FOV control, but has no licence and no usable source and
  sends readers to an installer on an unrelated github.io page: the usual shape of a malware lure. Do not download. ·
  checked 2026-12-02 · `not for us`
- Searched again, nothing found: a Mad Max VR mod (web and GitHub), any Apex-engine VR injector other than
  theHunterCotW-VR. · checked 2026-12-02 · [reported]

## Best next step [hypothesis]

1. **First-drawn eye on the game camera:** compare our DrawFrame-twice with theHunter's replay of BUILD + SUBMIT +
   PRESENT-PATH. If the description DrawFrame consumes (camera records at `[R+0x308]`, built by the game thread) is
   built before our eye-0 write, the first eye sees the game camera. The fix there was to set eye 0 before the
   build and replay the build for eye 1.
2. **Lighting and cyan patches:** list which of the nine `0x9ee7d0` callers fill `cbInstanceConsts` b1 slots 1-4
   with an inverse view-projection; the 3D fix names the consuming shaders (`01037617f0200a5c`,
   `e33d382c842e3824`, `f1dd384745c7075e`, and the shadow and decal sets). Also check scissor rects.
3. **Unlock all:** statically look for the cheat table's command strings (`unlock_all_max_upgrades`,
   `__specialcamera_freefly`) in MadMax.exe and the XVM scripts, and find the native call that takes them, or set
   scrap with the save editor.
4. **DoF:** skip or neutralise PS `f5efe4296f6ffea5` (and CS `a0c74b6c6279d9d1`) by 3Dmigoto-style bytecode hash in
   our proxy.
