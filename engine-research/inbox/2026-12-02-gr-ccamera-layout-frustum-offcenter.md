# /gr 2026-12-02: the engine's own names for the camera record (FOV, Prev*, frustum planes, off-centre flags)

Answers, in part, two OPEN rows: "true stereo, make it stable" (tests T2/T3 name camera offsets +0x594/+0x598/+0x59c,
+0x5b8 and +0x214/+0x254/+0x294) and "culling follows the game camera, not the eye" (find the cull frustum source).
Everything below is read from public source. Nothing was run against the game.

## Source

- **PabloCGSilva/mm_sdk** (public, no licence file, created 2026-11-19, pushed 2026-11-27): a small C++ SDK for Mad Max
  mods with class layouts carrying the engine's own member names, file `core/graphics/graphicsengine.h`,
  class `NGraphicsEngine::CCamera`. https://github.com/PabloCGSilva/mm_sdk [reported]
- Same author's Thunderdome mod source says its class layouts were read from a "GOG PDB" (`thunderdome.cpp`, comment on
  CArenaSpawner) and that its signatures were made on a **GOG 2015-12-07 build** (PE timestamp 0x566520B2).
  https://github.com/PabloCGSilva/MadMax-Thunderdome [reported]. Where that PDB comes from is not said.

## The layout, and how it lines up with our offsets

Laying the members out with 4-byte packing (CMatrix4f = 0x40, CPlane / CVector4f = 0x10, SCorner = 3 bytes), the
offsets come out exactly at the ones our reader measured, so the names below attach to our numbers
[verified-numerically 2026-12-02, n=7 offsets: 0x214, 0x254, 0x294, 0x594, 0x598, 0x59c, 0x5b8]:

| Offset | Member | Note |
| --- | --- | --- |
| +0x000 | m_OrthoValues (vec2) | |
| +0x008 | m_OffCenterTiles, +0x00c m_OffCenterTileX, +0x010 m_OffCenterTileY | built-in off-centre (tiled) projection |
| +0x014 | m_PreviousTransformF | then +0x054 m_TransformF, +0x094 m_TransformT0, +0x0d4 m_TransformT1 |
| +0x114 | m_ShakeTransform | camera shake as its own matrix |
| +0x154 | m_ProjectionF | +0x194 m_ViewF, +0x1d4 m_ViewProjectionF |
| +0x214 | m_PreviousProjF | +0x254 m_PreviousViewF, +0x294 m_PreviousViewProjectionF (our T3 "Prev*") |
| +0x2d4 | m_View | +0x314 m_ViewProjection, +0x354 m_PreviousProj, +0x394 m_PreviousView, +0x3d4 m_PreviousViewProjection |
| +0x414 | **m_FrustumPlane[6]** | the cull frustum (6 x 16 B) |
| +0x474 | m_AABNormal[12] | box-test normals |
| +0x534 | m_Distance[6] | |
| +0x54c | m_ClosestCorner[6] (3 B each) | |
| +0x55e | bit flags: m_UseOffCenter, m_ScreenshotSeriesRunning, m_Ortho, m_ComputeView, m_DirtyProjection, m_IsRenderCamera | bit order inside the byte not checked |
| +0x560 | **m_ConePos**, +0x56c m_ConeAxis | a second, cone-shaped cull volume |
| +0x578 | m_ConeAngleOuterTan, ...CosReci, ...Cos, ...TanReci, m_ConeAngleGuardTan, ...CosReci, ...Cos (to +0x590) | |
| +0x594 | m_FOVT0, +0x598 m_FOVT1, +0x59c m_FOV | our T2 FOV triple: two interpolation ends and the current value |
| +0x5a0 | m_FOVProjFactor, +0x5a4 m_FOVFactor | |
| +0x5a8 | m_Near, +0x5ac m_Far | |
| +0x5b0 | m_FactorR, +0x5b4 m_FactorU | |
| +0x5b8 | m_AspectRatio | our T2 aspect |
| +0x5bc | m_FixAspectRatio (bool), then m_Width, m_Height, m_AABB | padding after the bool assumed |

## What this suggests [hypothesis]

- **Culling row:** the cull test reads this camera's own `m_FrustumPlane[6]` (+0x414), box normals (+0x474) and a cone
  (+0x560..+0x590). If DrawFrame-per-eye leaves these at the game camera, the cyan wedge at 30 deg head yaw is
  explained. Either recompute them for a frustum covering both eyes (widen once, as theHunter-VR's "one wide render"
  plan does), or find who fills them (`m_ComputeView` / `m_DirtyProjection` flags at +0x55e suggest a lazy recompute
  that setting the dirty bit could trigger).
- **T2 / eye_proj=1 breaking lighting:** the engine has its own off-centre projection (`m_UseOffCenter`,
  `m_OffCenterTiles/X/Y`, used with `m_ScreenshotSeriesRunning` for tiled screenshots). An asymmetric eye frustum
  expressed through that path may be one the nine "rebuild a symmetric projection" routines already honour, instead
  of a projection matrix they overwrite. Worth a static look for readers of +0x8..+0x10 and the +0x55e bit.
- **T2 write set:** writing only +0x594/+0x598/+0x59c and +0x5b8 may not be enough; `m_FOVProjFactor` /
  `m_FOVFactor` (+0x5a0/+0x5a4) and `m_FactorR` / `m_FactorU` (+0x5b0/+0x5b4) look derived from FOV and aspect and
  are likely what the lighting shaders' constants are built from.

## Do not reuse its addresses

mm_sdk's `CMETHOD(gog, steam, ...)` addresses are for the **2015-12-07** GOG build. Our installed `MadMax.exe` is
PE timestamp 0x565D5965 (**2015-12-01**), and its bytes at mm_sdk's GOG function addresses are not function starts
(0x1405F3CB0 `GetCameraMatrix` is mid-instruction; 0x140211FD0 `IsGuiOccludingMainDraw` is `ret 0` + int3 padding)
[measured 2026-12-02, read from the exe file, nothing run]. Class layouts carry over (above); addresses do not.
The Thunderdome mod finds its functions by byte signature (`tools/gen_sigs.py`), so its signatures, not its
addresses, are the reusable part.
