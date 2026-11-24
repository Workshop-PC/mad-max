# Mad Max (GOG) - reader job 1, part C: render path (final static status) and public knowledge

Supersedes nothing; adds to `2026-11-24-reader-job1-render-path-interim.md` (same author). VAs, base 0x140000000.

## Q3 additions after the interim file

### Frame / present chain [measured call edges; roles inferred-static, medium]
- `Present` wrapper **0x140f1a490** (pdata 0x140f1a490-0x140f1a547): `swapchain=[this+0x20]`,
  `Present([this+0x1bc], 0)`, then on 0x887a0005/0x887a0007 calls `device->GetDeviceRemovedReason` (vtbl +0x138 on
  `[this+0x28]`). [measured]
- Called from two places [measured]:
  - 0x14089a430 inside 0x14089a420, which is called from **0x1408aa156 inside 0x1408a9da0** (pdata 0x1408a9da0-0x1408aa20b).
    0x1408a9da0 is called once, from **0x14027ccc0** (a chained chunk 0x14027cc09-0x14027cccf of a large loop function).
    Reading: 0x14027cc09 is the main/frame loop and 0x1408a9da0 is a per-frame "finish frame and present" step
    [inferred-static, medium]. Calls made by 0x1408a9da0 before Present, in order: 0x1408f9570, 0x140f1a550,
    0x140f2c420, 0x140889440, 0x14076bd40, 0x140886c50, 0x1408dcc10, 0x1408f13a0, 0x1408f7110 [measured]; one of these
    (or work the DrawThread does) is the scene submission [hypothesis].
  - 0x14087ada9 inside 0x14087ad40: a loop that keeps presenting while a lock-free flag is set (looks like the loading /
    "busy" screen presenter) [inferred-static, medium].
- Main loop neighbours before the frame call (0x14027cbf0..0x14027cc96): 0x14087a460, 0x14087ae10, 0x14036fab0,
  0x1405d9ff0, 0x1408c5000, 0x140881940, 0x14087a4c0 [measured]; game update vs render-list build not separated yet.

### Status of the three asks
- (a) camera view/projection writer + struct offsets: **not found statically.** The engine strips names; no `CCamera`
  RTTI with matrices (camera logic is `CCameraObject`/`CCameraDirector`/`CCameraControlManager` + modifiers). What is
  certain is the GPU side: VS b0 `Globals[0..3]` = ViewProj, `Globals[9].xyz` = eye position [measured/inferred-static,
  see interim file].
- (b) a clean "render one camera view" call: **not found; it may not exist as one call.** The Apex renderer is
  render-block based: blocks queue sort keys (`CRenderBlockGeneralMM` virtual 0x1408d4e00 reads the render context at
  `rdx+0xeec` and builds a 64-bit key), passes (`CRenderPass` subclasses: DepthWrite, Shadow, Lighting, PostEffect, SSAO,
  SSDecalResolve...) then draw them, apparently on a `DrawThread` (created in 0x1408ac6f0). Nearest equivalent
  [hypothesis]: the per-frame draw-thread job that walks the pass list for the main view. Running that twice needs
  (1) the per-object WorldViewProj to be recomputed per eye - they are CPU-premultiplied into `cbInstanceConsts` - so the
  eye camera must be set in the render context before the blocks' constant writer runs, and (2) the pass list to be
  replayable (G-buffer, lighting, post). This is harder than Hard Reset's single RenderCameraView.
- (c) GlobalConstants CPU fill: **not found statically** (buffer sizes come from shader reflection, not immediates).

### Recommended next step (live, uses the b002 proxy) [hypothesis, cheap]
Log once per distinct caller: `ID3D11DeviceContext::Map`/`Unmap`/`UpdateSubresource` on (i) the buffer bound to VS b0
(512 B) and (ii) buffers bound to VS b1 that are 64-352 B, with `_ReturnAddress()-exebase` and thread id; also log the
caller RVA of `VSSetConstantBuffers(0, ...)`. Then walk 2-3 return addresses (RtlCaptureStackBackTrace) up from each.
The shared ancestor of the b0 fill and the b1 instance writes, below 0x1408a9da0 or inside the DrawThread, is the
per-view draw; the struct the b1 writer reads its ViewProj from is the per-view camera (a). Hand those RVAs back and
the reader can decompile them precisely.

### Stereo-friendly facts
- Globals[9] (eye position) and Globals[0..3] (ViewProj) are what must change per eye in the b0 buffer; every object
  VS also needs its own per-eye WorldViewProj (b1/b3) [measured layouts].
- `MakeWindowAssociation(hwnd, 3)` at 0x140f210da blocks Alt+Enter [measured].
- `D3DPERF_SetOptions(1)` at 0x140f255b1 blocks PIX [measured].
- Shipped camera tools usable as a control: Capture Mode free camera, V cockpit view, `__specialcamera_freefly`
  [reported].

## Q4 public knowledge (web research 2026-11-24; nexusmods/wsgf/pcgamingwiki pages returned 403, items marked
"(snippet)" are from search excerpts; PCGW read through its API)

- **Camera/FOV:**
  - "FOV And Camera Tweaks" v3.0 by erico9871 (Nexus mod 140): a loose-file `dropzone` mod that overrides
    `dropzone\global\global_cameras.blo` (FOV 110-150%, pitch, experimental first person). No exe patch. (snippet)
    https://www.nexusmods.com/madmax/mods/140
  - "Mad Max FOV Changer" (Nexus mod 21). https://www.nexusmods.com/madmax/mods/21
  - WSGF: native Hor+. https://www.wsgf.org/dr/mad-max/en
  - Ultrawide cutscene fix: https://github.com/RoseTheFlower/UltrawideIndex/releases/tag/madmax
  - No published camera addresses. [reported]
- **Cheat Engine:**
  - reverser69, "Mad Max 1.03 AOB" (GOG and Steam 1.03): skip intro (`dis_intro=1`), HUD toggle, and a
    function-call handler that runs the engine's `__specialcamera_freefly`, `__specialcamera_movie`,
    `__specialcamera_cancel` and `cam.activate.*` / `cam.deactivate.*` commands; `__TeleportToCamera` does not work.
    https://fearlessrevolution.com/viewtopic.php?t=15023
  - Paul44 table v4.51 (teleport, free roam): https://fearlessrevolution.com/viewtopic.php?t=13197
  - FRAMED table (photo-mode range, FOV, aspect ratio): https://framedsc.com/GameGuides/MadMax.htm
  - No view-matrix AOBs published. [reported]
- **VR:**
  - No official VorpX profile. A community Geometry-3D cloud profile by dellrifter22 (2018) shows the HUD in one eye.
    Its tips: 4:3 resolution, max FOV via Capture Mode, and `[Graphics] ShadowsQuality=0`, `DynamicShadows=0` to fix
    shadows that differ between the eyes. https://www.vorpx.com/forums/topic/mad-max/
  - A 2024 post says that profile is broken. https://www.vorpx.com/forums/topic/mad-max-2/
  - No other VR injector found. [reported]
- **3D Vision:**
  - DarkStarSword + DHR 3DMigoto fix (shadows, halos, decals, reflections, bloom, lens flare, HUD, sun):
    https://github.com/token0/3d-fixes/tree/master/Mad%20Max
  - Its d3dx.ini lists 58 shaders by hash. The only constant-buffer copy it does is VS cb13 <- PS cb1 for bloom; it
    copies no view-projection matrix.
  - Rubini's Geo-11 update (Feb/Apr 2024, tested on GOG 1.03) fixes all HUD elements and adds DoF control.
    https://helixmod.blogspot.com/2024/02/mad-max-geo11-dx11.html
  - So stereo-correcting this game took per-shader fixes (shadows/lights/decals/reflections). Expect the same list of
    screen-space effects to need care when two real views are rendered [inferred].
- **ReShade depth:** works; you may need to pick the right buffer, and possibly set reversed depth
  (`RESHADE_DEPTH_INPUT_IS_REVERSED`). (snippet) https://www.nexusmods.com/madmax/mods/48
  The game has FXAA only, no MSAA (PCGW).
- **Config/intros:**
  - PCGW: `<game>\settings.ini` plus `Documents\WB Games\Mad Max\Saves\Settings.sav`. A known bug can zero
    settings.ini (MadMaxFix, Nexus 215).
  - `[Graphics] EdgeFade=0` removes the vignette. (snippet)
  - Skip intros: Nexus mod 99 puts blank Bink files in `dropzone` (https://www.nexusmods.com/madmax/mods/99), or the
    PCGW no-intro pack https://community.pcgamingwiki.com/files/file/2027-mad-max-no-intro-mod/
  - DoF disabler: https://community.pcgamingwiki.com/files/file/2366-mad-max-depth-of-field-disabler/
  - The `dropzone` loose-file override is confirmed by these mods and by the exe strings [measured].
- **Tools:** no confirmed Mad Max archive unpacker. deca (https://github.com/kk49/deca) supports JC3/JC4/RAGE 2, not
  Mad Max; candidates are Gibbed JC4 and apex-tools. A JC3 first-person mod also uses dropzone. [reported]

## Scripts used (staging, re-runnable)
`~/github-backups/staging/mad-max/work/`:
- `strs.py`: string dump.
- `rdef.py` / `rdef2.py`: DXBC RDEF cbuffer layouts.
- `shdis.py`: disassembles every shader in the bundle through d3dcompiler_47; output in `dis/`.
- `mmcs.py`, `callers2.py`, `scanpat.py`, `pdata.py`, `vt.py`: capstone helpers (direct-call xrefs, pattern scan,
  pdata bounds, vtable dump).
