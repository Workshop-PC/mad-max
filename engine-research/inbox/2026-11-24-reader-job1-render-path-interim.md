# Mad Max (GOG) - reader job 1, part B (INTERIM): render path toward true stereo

Static only (MadMax.exe GOG build, base 0x140000000; Shaders_F.shader_bundle). VAs below; RVA = VA - 0x140000000.
Tags: [measured] read from the file; [inferred-static] reasoning from code/shader text; [hypothesis].

## Headline for the stereo half

1. **The frame constant buffer is `GlobalConstants`, bound at register b0 in VS and PS** [measured, RDEF of all
   1363 shaders in the bundle; 651 shaders use it, always at b0]. Layouts [measured]:
   - VS: 512 bytes = `float4 Globals[20]` (320 B) + `row_major float4x4 ShadowTransform[3]` (192 B).
   - PS: 2352 bytes = `float4 Globals[17]` (272 B) + `LightPositions[65]` + `LightColors[65]`.
   - **Globals[0..3] = the world -> clip ViewProjection** (row-vector form: `pos.x*G[0] + pos.y*G[1] + pos.z*G[2] + G[3]`)
     [measured: e.g. shader #23 at bundle offset 0xefb0 and #105 at 0x323c0 are exactly that, 5 instructions].
   - **Globals[9].xyz = camera (eye) world position** [inferred-static, high: `world_pos - cb0[9].xyz` is the most common
     use, 90+ sites]. This is almost certainly the "GlobalConstants slot 9" of the earlier Steam attempt (it moved
     ~6.8 units on the V cockpit toggle) [inferred-static].
   - Globals[8].xyz = a light/sun direction (`dp3 n, -cb0[8]`) [inferred-static]; Globals[12..13] fog params
     [inferred-static]; Globals[4] another world-space offset/position [hypothesis].
2. **Most geometry does NOT use Globals[0..3].** Only ~17 of 335 vertex shaders read Globals[0..3]. Models, skinned
   characters, cars etc. read a **per-object `WorldViewProj` that the CPU premultiplies per draw** [measured]:
   - 113 VS have `cbInstanceConsts { row_major float4x4 WorldViewProj; ... }` at b1.
   - Skinned VS: `InstanceConsts[8]` at b3, rows 0-3 = WorldViewProj, rows 4-7 = World; `MatrixPalette[256]` at b4
     [measured shader #12, offset 0x7120].
   - Instance buffer widths seen: 64, 80, 96, 128, 144, 160, 192, 256, 352 B [measured] - which matches the earlier
     session's "constant buffers 192/128/96/64" edits [reported (control_profiles mad-max.json)].
   - **Consequence [inferred-static, high]:** patching GlobalConstants alone moves only sky/fullscreen/simple passes;
     per-eye rendering needs the CPU camera changed BEFORE the render blocks compute WorldViewProj, i.e. run the
     engine's scene draw twice with a per-eye camera (the Hard Reset b012 pattern), or rewrite every instance buffer.
3. The engine renders on a **separate draw thread**: thread named `DrawThread` is created in FUN_1408ac6f8
   (string ref at 0x1408aca1e, thread object at owner+8, created by 0x1408ab010; a second 0xe8-byte object built right after is stored in the
   global at VA 0x1418600d8 by `mov [rip+0xfb362f], rbx` at 0x1408acaa2) and an update thread
   `RenderUpdateThread` in FUN_140292120 (ref 0x1402924e5) [measured string xrefs; roles inferred-static].
   So the game thread builds render-block lists and the draw thread replays them: the "render one camera view twice"
   call is most likely on the draw thread, per render pass [hypothesis, to confirm live].

## D3D11 / DXGI sites [measured unless marked]
| What | VA | Note |
|---|---|---|
| Device creation function | FUN_140f254b0 (to 0x140f25b14) | creates factory, enumerates adapters, creates device |
| `D3DPERF_SetOptions(1)` | 0x140f255b1 | disables PIX capture - patch/skip if PIX is wanted |
| `CreateDXGIFactory1` | 0x140f255c4 (factory stored at device+0x18) | 2nd call site 0x140f17532 |
| `IDXGIFactory1::EnumAdapters1` | 0x140f25620 (vtbl +0x60) | |
| `D3D11CreateDevice` | 0x140f25763 | only call site |
| Swap chain creation function | FUN_140f20f20 (to 0x140f21573) | |
| `IDXGIFactory::CreateSwapChain` | 0x140f2109c (vtbl +0x50): this=[obj+0x18], device=[obj+0x28], out=&[obj+0x20], hwnd from [obj+0x340] | error code 7 = SWAPCHAIN_CREATION_FAILED |
| `MakeWindowAssociation(hwnd, 3)` | 0x140f210da | blocks Alt+Enter and window changes |
| `IDXGISwapChain::Present(sync=[obj+0x1bc], 0)` | 0x140f1a4d9 (swapchain at [rsi+0x20]) | inferred-static, high (vtbl +0x40 on the swap-chain field) |
| Graphics error reporter | 0x140f17250(obj, code, hr) | codes: 2 factory, 4 output, 7 swapchain, 8 backbuffer |

## Camera classes (RTTI) [measured]
`CCameraControlManager` (singleton `CAvaSingle<CCameraControlManager>`; vtable 0x1412508e0), `CCameraDirector`
(vtable 0x141251280), `CCameraObject` (vtable 0x141261d68, 40+ virtuals), `CSpecialCameras`, `CCameraTreeNode`,
`CCameraTransition`, `CMatrixProxy_FixedCamera`, `CMatrixProxy_CharacterCameraBone`, and ~35 `CCamera*Modifier`
classes (Shake, Dof, DynamicFovDof, MotionBlur, Vignette, PictureMode, VehicleOffset, Spring, Collision ...).
Debug camera functions callable through the engine's function table: `__specialcamera_freefly`, `__specialcamera_movie`,
`__specialcamera_set_transform`, `__specialcamera_input_enable/disable`, `__TeleportToCamera` [measured strings;
`__specialcamera_freefly` also reported working via a CE table (fearlessrevolution t=15023)].
Render-block classes: `NGraphicsEngine::IRenderBlock` / `CRenderBlock` with `CRenderBlockGeneralMM` (vtable 0x141292da8),
`CRenderBlockCharacter`, `CRenderBlockCarPaintMM`, `CRenderBlockWindow`, terrain/grass/sky/fog/particle blocks, and
pass classes `CRenderPass`, `CDepthWritePass`, `CShadowPass`, `CLightingPass`, `CPostEffectPass`, `CSSAOPass`.
GeneralMM's virtual at 0x1408d4e00 reads the render context (`rdx+0xeec`) and builds a 64-bit sort key: it QUEUES
draws, it does not draw [inferred-static].

## NOT yet found (status of the three asks)
- (a) the function that writes the camera's view/projection each frame and its struct offsets: NOT found yet. No
  plain `CCamera` class, no named strings. `tanf` is called from 6 sites (0x140715079, 0x140715d92, 0x1407983ba,
  0x140865954, 0x140fa0296, 0x140fa0582); none is clearly the projection builder yet.
- (b) a clean "render one camera view" call: NOT found yet; best lead is the DrawThread owner (FUN_1408ac6f8).
- (c) the CPU fill of GlobalConstants: NOT found statically (sizes are not immediates; the engine likely sizes CBs
  from shader reflection).

## Fastest live route to (a)-(c) with the existing dxgi proxy [hypothesis, cheap to try]
Hook `ID3D11DeviceContext::Map` (vtbl 14) / `Unmap` (15) / `UpdateSubresource` (48) and `VSSetConstantBuffers` (7).
For the buffer later bound at VS b0 whose size is 512, log `_ReturnAddress()` minus the exe base once: that RVA is the
GlobalConstants fill (c). Read Globals[0..3] and Globals[9] there. For the b1 buffers that carry `WorldViewProj`, log the
caller RVA once: that is the render-block constant writer; one level up it reads a shared ViewProj from the render
context - the pointer it reads is the per-view camera (a). The thread id of those calls tells whether drawing is on the
DrawThread (b). Walk two return addresses up from the b0 fill to find the per-view/per-pass loop.
