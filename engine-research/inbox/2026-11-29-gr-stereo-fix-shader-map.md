# /gr 2026-11-29: what the two public 3D-Vision fixes say about lighting, HUD, depth of field and scissor

Sources: DHR/DarkStarSword 3Dmigoto fix, full source and commit history
(https://github.com/DarkStarSword/3d-fixes/tree/master/Mad%20Max, October 2015), and Rubini's 2024 v4 fix built on
**GOG v1.03, our build** (https://helixmod.blogspot.com/2024/02/mad-max-geo11-dx11.html; only the text files of
the author-hosted zip were read, in an isolated scratch folder; no DLL was extracted, nothing was installed). The
hashes are 3Dmigoto shader hashes. [hypothesis] That is a 64-bit FNV-1 over the shader bytecode, so a proxy can
reproduce them at `Create*Shader`; check that before relying on it.

## Lighting out of line / cyan patches (open row: nine routines rebuild a symmetric projection)

- The deferred light, shadow, decal and reflection pixel shaders rebuild world position from the depth buffer
  with an **inverse view-projection sent per draw in `cbInstanceConsts` (b1) slots 1-4**. The fix inverts it back
  to VP inside the shader to correct it per eye. Shaders: `01037617f0200a5c`, `e33d382c842e3824`,
  `f1dd384745c7075e` ("Work out the view-projection matrix from its inverse"). The shadow set ("Correct shadow
  placement"): `15844cfa1dcf9fc1`, `24ef861edcb59892`, `2836a797b2e54f76`, `4cc8c32b9bb9c684`, `589de67ffd39f43e`,
  `7128fc02253628a5`, `73d678a30f41beb6`, `92732368c05b8c38`, `b28861d8d9bdb9ab`, `c8b3fb66eda23cd4`,
  `d09b2165321f05cf`, `d5dcb4199ffff7b4`, `e762340e6296e9e6`. Decals and projected lights ("Need to adjust before
  subtracting InstanceConsts[4]"): `0d884cd1c48d20ef`, `40ee678464eb9621`, `55703687ecdf6ad0`, `8192feb0e90f8ef4`,
  `a8dbc6f4bb55b8ff`. One VS (`3d4200b00bf79ba3`) takes the inverse from `TypeConsts` (b2) slots 1-4.
  [reported; reading of the code: inferred-static]
- [hypothesis] This is where the rebuilt symmetric projection lands: the CPU makes inverse(VP) per light/decal
  draw from its own projection (the `0x9ee7d0` callers). Writing an eye projection only to S+0x154 then leaves
  b1[1..4] on the mono frustum, which matches "dark ground, cyan patches" in b013. **Check:** at one deferred-light
  draw per eye, dump b1 slots 1-4 and compare with inverse(eye VP).
- The depth linearisation in the fix, `depth = 1 / (z * 9.9999752 + 0.000025)` (from frame analysis), is about
  0.1/z: reversed infinite depth with near 0.1. That agrees with the dossier. [reported + checked by arithmetic]
- `rasterizer_disable_scissor=1` in the fix's ini. [hypothesis] The game sets scissor rects (light bounds), worked
  out on the CPU from one camera. If they come from the game camera rather than the eye, lights get clipped in the
  eye's picture: another candidate for patches.
- Bloom: the 90x90 R11G11B10 target `b190ee3c` had to be forced stereo, and the bloom VS `e9849e745227d124` needs the
  PS cb1 light depth ("lens flare opacity calculated from the wrong spot on the depth buffer"). Only matters if
  sun bloom or flare comes out wrong in one eye. [reported]

## HUD (open row: HUD drawn into both eyes)

- HUD pixel shaders (Rubini v4): `d685c922981ea997` (car, aim, objective icons, map and menu; VS
  `1fd06d5f04ebdbc8`), `367360567fc2f48e` (rifle crosshair), `d2b210c367fac2c0` (car number; VS
  `cfe7000bfde1c606`), `a94ab56d88f2e781` (rifle body), `70abf32133fb0973` (sparks; VS `04e1c9522657cfad`),
  `d20491e51d02983a` (map; VS `25b0715bd7ecd7a5`). Further HUD VS (2015): `3d315f875f803e99`, `8cb61034988bb7f2`,
  `baca02da05ae3629`, `d4fbcc1e2020258e`. Texture hashes for the icons, crosshair, map and menu are in the ini.
  [reported]
- The HUD vertex shaders tell flat screen-space HUD from world-placed icons by **clip `w == 1`** (flat HUD has
  w = 1; world icons do not). That is a cheap per-draw test for "send to the HUD quad" versus "leave in the
  world". [reported, from the shader code]

## Depth of field and in-car blur (open row: no command-line switch)

- The DoF blur is PS **`f5efe4296f6ffea5`**: a separable blur that takes 4 taps at ±`cbOffset.Offset` (b1) with
  0.35/0.15 weights. Rubini divides the offset by an ini value, and his first-person-drive key sets 100, which is
  "clean inside car view (no more blur)". So zeroing `cbOffset` b1 (or skipping the draw) for that shader should
  remove the cockpit near blur that `Graphics.HQDof` did not. It needs the game's DoF option set to "normal".
  [reported; effect on our build: hypothesis]
- The FRAMED "HUD Removal Tool" removes near and far DoF with a **compute-shader** override `a0c74b6c6279d9d1-cs`.
  So part of DoF is a compute pass. [reported] https://framedsc.com/GameGuides/MadMax.htm
- No public grain toggle was found.
