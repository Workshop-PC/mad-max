# Reader job 4: first-person camera, camera chain, player transform (2026-11-24)

Static reading of MadMax.exe (GOG, PE timestamp 1448958309, base 0x140000000) plus a public web sweep.
Nothing was launched or attached. Tags: [measured] = read straight from the file's bytes;
[inferred-static] = my reading of the code; [reported (source)] = someone else says so; [hypothesis] = a guess still to be tested.

## Short answers

1. **Public mod: yes, one exists, and it is only a data file.** It is "FOV And Camera Tweaks" by erico9871, Nexus mod 140, v3.0, May 2025. It replaces `dropzone\global\global_cameras.blo`. It has no DLL and patches no code. The page says the camera is "just attached to the head" of the normal model, with the body either hidden or shown. There is also a "Hardcore_FPV_Camera" file that stays in first person during combat. The page does not give the bone name, the offsets or the near-clip values. [reported (nexusmods.com/madmax/mods/140)] So a dropzone file alone can give a head-locked on-foot camera. Known problems: Max does not turn with the camera; the standard version drops back to third person in combat; the view jumps above the car when you get in. The author has stopped working on it. [reported (same page, Posts tab)]
2. **Where to replace the camera on the game thread.** Detour `0x140878270`. I call it `SetRenderCameraTransform(GFX, const float M[16])` [inferred-static]. It is called once per frame on the game thread. It copies M into both +0x94 and +0xd4 of the active render camera `[GFX+0x5e0]`. Then, still in the same frame and before 0x14076bd40 copies the camera into the snapshot, the per-camera update 0x1408926f0 builds CamWorld +0x54, View, Proj and ViewProj from it. Swapping M for "Camera/Head bone world x headset pose" at this point feeds every later consumer (render snapshot, culling, LOD, audio listener) with one consistent matrix. A second option, if game logic must keep seeing the original camera, is a post-hook on 0x1408926f0 that rewrites only the render matrices (details below).
3. **Max's world transform: `CCharacter + 0x1d8` is a 4x4 world matrix** (16 floats; translation in the fourth row, so position = floats at +0x208/+0x20c/+0x210) [inferred-static]. The game builds bone world matrices as `boneModel x [char+0x1d8]`. Max's skeleton has bones named **"Camera"** (hash 0xb5adaf2e) and **"Head"** (hash 0xa877d9cc) [measured: hash constants in the code; names found by matching Jenkins lookup3 hashes].

## (1) Public: details

- Nexus mod 140, files: v1.0 and v2.0 (27 Apr 2025), v3 main (04 May 2025, 3.0 MB), Hardcore_FPV_Camera v1.0 (08 May 2025, 1.2 MB, "1st person view only. SEE README IN ZIP."). Other options in the mod: FOV +110 to +150 %, auto-centre off, 90 degree pitch on all cameras, a static car camera, and no transitions or shakes. Binocular and sniper aiming are unchanged. [reported (nexusmods.com/madmax/mods/140, ?tab=files, ?tab=posts; read through a reader proxy because Nexus returns 403 to direct fetches)]
- The author says you must use the in-car "toggle fps view" once. Camera collision lifts the view above the car when you get in, and they could not fix this. [reported (Posts tab)]
- The game itself has first person only in vehicles. The Feral manual lists "Toggle FPS camera" (V) only under Vehicles. [reported (feralinteractive.com manual, madmax)]
- Format and tools: Gibbed.MadMax `ConvertProperty` converts RTPC property containers to XML and back (`-e`/`-i`). RTPC magic is `0x43505452`, version 1: a tree of nodes keyed by name hash with typed properties (float, vec, mat4x3, ObjectId, ...). [reported (github.com/gibbed/Gibbed.MadMax)] global_cameras.blo should be an RTPC file that ConvertProperty can open [hypothesis: not confirmed anywhere]. The madmax_savegame_editor_project also has a Python `rtpc.py` reader. [reported (github rick-thompson/madmax_savegame_editor_project)]
- Cheat Engine: reverser69's "Mad Max 1.03 AOB" table (FearLess, t=15023) can call the game's debug commands, for example `__specialcamera_freefly`, `__specialcamera_debug`, `onground.camera.coordinator.activate`, `cam.activate.binocular`. It has no first-person feature. The FRAMED table covers only photo-mode camera range, FOV and timeflow. [reported (fearlessrevolution.com t=15023; framedsc.com/GameGuides/MadMax.htm)]
- Why a data file is enough [inferred-static + hypothesis]: the class list contains camera-tree modifiers. These are CCameraDistanceModifier, CCameraFollowModifier, CCameraUpModifier, CCameraInputToOrbitModifier, CCameraCollisionModifier, CCameraTargetObjectModifier, CCameraGlobalAttachmentModifier, CCameraShakeModifier, CCameraVehicleOffsetModifier and others. There are also four matrix proxies the tree can aim at: **CMatrixProxy_CharacterHip, CMatrixProxy_CharacterHead, CMatrixProxy_CharacterRightHand, CMatrixProxy_CharacterCameraBone**. The behind-and-above offset comes from modifier data in the .blo. A .blo that targets the Head proxy with zero distance would give the mod's "attached to the head". [hypothesis]

## (2) Static: how the camera matrix is produced each frame

All of this runs on the game thread [inferred-static].

```
0x14039f100  per-frame camera/render-prep task (game thread)
  -> 0x14061be10(camsys = *(void**)0x141715ff8, dt=[0x14171e928], alpha=[0x14171e92c], x=[0x14171e938])
       camsys+0x1a0 <- camsys+0x270 (previous state, 0xd0 bytes)
       0x14064b3b0(camsys+0x480, camsys+0x190)   camera director / tree update
       0x14061aa80(camsys+0x3a0, ...), 0x1405fb330(camsys+0x3a8, ...), 0x140641ce0(camsys+0x480, ...)
       0x1405f4390(camsys)                      APPLY to render camera:
            out = ([camsys+0x480+0x400] != -1) ? camsys+0x480+0x260 : camsys+0x270
            0x140878270(GFX, out)               +0x94 = +0xd4 = out (4x4 world)   <== HOOK HERE
            0x1408872b0(GFX, fov = out[+0x40])  +0x594 = +0x598 = fov, sets proj-dirty bit 0x10 in +0x55e
       0x1405fc200(camsys)                      (large; post-update)
       0x140608530([camsys+0x18], &S)           camera shake -> S (starts as identity)
       0x140878400(GFX, &S)                     active camera +0x114 = S (shake)
       jmp 0x14089a1f0(GFX, dt, alpha)          for each camera in list [GFX+0x5f8]: 0x1408926f0(cam, dt, alpha)
  -> 0x1408f9f70(...), 0x1408a2240()
  -> 0x14089fe70([...])                         debug cube-map capture only (sets FOV pi/2, writes +0xd4); not the normal path
```

- `0x1408926f0(cam, dt, alpha)` is the per-camera update [inferred-static]:
  1. History: +0x394 <- +0x2d4, +0x354 <- +0x154, +0x3d4 <- +0x314, +0x14 <- +0x54.
  2. `0x1409f98e0(out=+0x54, a=+0x94, b=+0xd4, t=alpha)` blends two matrices. If t <= 0 it copies a; if t >= 1 it copies b; otherwise it blends them (it looks like a rotation slerp plus a lerp of position). So **+0x94 = previous target and +0xd4 = current target**. Because 0x140878270 writes both with the same M, the blend does nothing on the normal path.
  3. FOV = lerp(+0x594, +0x598, alpha).
  4. `0x140047d70(+0x114, out, +0x54)`, then +0x54 <- result: applies the shake matrix S to CamWorld. Then +0x114 <- identity.
  5. If flag 8 in +0x55e: +0x2d4 <- inverse(+0x54) (View source).
  6. If flag 0x10, or +0x598 != +0x59c: rebuild projection +0x154 (atanf, aspect +0x5b8) and write +0x59c.
  7. +0x314 = +0x2d4 x +0x154 (0x140038540). Unless flag 2: 0x140885f10(cam, +0x54).
  8. Copies: +0x194 <- +0x2d4 (View), +0x1d4 <- +0x314 (ViewProj), +0x214 <- +0x354, +0x254 <- +0x394, +0x294 <- +0x3d4. Then 0x1408854b0(cam) -> +0x5a4.
- Accessor corrections (these replace my earlier job-3 labels): 0x140878240 = SetActiveCamera(GFX, cam) (sets [GFX+0x5e0] and proj-dirty); 0x140878250 = set snapshot [GFX+0x5e8]; 0x140878260 = get snapshot; **0x140878270 = SetRenderCameraTransform** (the earlier note called it the camera getter, which was wrong); 0x140878400 = SetCameraShake (+0x114).
- 0x140878270 has only two callers: 0x1405f43de (the per-frame apply above) and 0x1405f44eb. The second is in 0x1405f44a0, `CameraSystem::SetTransform(M)`, which also writes camsys+0x270 and +0x1a0, so it is used for teleports and cuts. 0x1405f4440 is the matching getter: it copies the director output, or camsys+0x270, into a caller buffer. [inferred-static]
- Director output block: director = camsys+0x480. Mode/state int at director+0x400 (-1 = none, so the fallback camsys+0x270 is used). Output world matrix at director+0x260, FOV at director+0x2a0. CCameraDirector vtable 0x141251280 (2 slots: 0x14061eec0, 0x1405fccd0). [inferred-static]

### Recommended hook (game thread, before 0x14076bd40)

Option A, simplest: detour **0x140878270** (`void(void* gfx, const float* M)`). Its prologue is 5+1+4+7 = 17 bytes of plain instructions (`mov [rsp+8],rbx; push rdi; sub rsp,0x20; mov rbx,[rcx+0x5e0]`), so a 14-byte absolute jump fits with no rip-relative fix-up [measured: bytes at 0x140878270]. In the detour:
- `bone = CameraBoneWorld(player)`, or Head, see section 3. Build `Mvr = HMD_local x yaw-only(bone)` with the position taken from the bone, then call the original with Mvr.
- Pass the original M through when not on foot or in a cutscene. The director mode at camsys+0x480+0x400 or the special-camera flag may tell these apart [hypothesis].
- Also force +0x114 to identity (or skip 0x140878400) to remove camera shake in VR.

Effect: game systems that read the camera (+0xd4, translation at +0x104, which game logic reads, see job 3) will see the head camera. Aim raycasts and the audio listener will then follow the head [hypothesis: probably wanted].

Option B, render-only: post-hook **0x14089a1f0** (after the camera-list update) or **0x1408926f0** for the active camera. Then rewrite:
- +0x54 = Mvr
- +0x2d4 = +0x194 = inverse(Mvr), using 0x1409eea60
- +0x314 = +0x1d4 = +0x2d4 x +0x154, using 0x140038540

This leaves +0xd4 (game-side) untouched. Finalize 0x140886c50 later converts to reversed Z from the source copies, so writing the source matrices (+0x2d4/+0x314) is what counts. The stereo split already done on the draw thread still applies its per-eye offset on top.

## (3) Player character transform

- char = `*(*(*(void**)0x141715fb8 + 0x37a8) + 0x20)` (from job 3; CCharacter vtable 0x1411c0da8, 35 slots).
- **`char + 0x1d8` = 4x4 world matrix** (row-vector layout like the rest of the engine; translation at +0x208). Evidence: 0x140108e30 `CCharacter::GetBoneWorld(char, boneHash, out)`:
  - It maps the hash to a bone index through the skeleton at `[char+0x1c30]` (0x140609550). 0xdeadbeef, the lookup3 hash of "", counts as "no bone" and becomes 0.
  - It gets the bone's model-space matrix (0x1406096a0).
  - Then `out = boneModel x [char+0x1d8]` (0x140038540).
  - The sibling 0x140108e90 does the same through 0x140609b40, which is probably the previous-frame or bind matrix [hypothesis].
  [inferred-static]
- Position also comes through `char+0x1c0`: 0x1406339d0 calls vtable slot +0x20 on `[char+0x1c0+0x138]` (a physics/transform component), which returns a vec3. Slot +0x190 on the same object returns a matrix whose +0x20 is read. [inferred-static]
- Matrix proxies (all 0x28 bytes: vtable; +0x08/+0x10/+0x18 = character handle or weak pointer, null = player via 0x1400fbf10; +0x20 = bone hash):

  | class | vtable | ctor | bone hash | bone name |
  |---|---|---|---|---|
  | CMatrixProxy_CharacterHip | 0x14121a130 | 0x14043f640 | 0x68c6a89f | (not matched) |
  | CMatrixProxy_CharacterHead | 0x14121a158 | 0x14043f670 | 0xa877d9cc | "Head" |
  | CMatrixProxy_CharacterRightHand | 0x14121a180 | 0x14043f6a0 | 0xd563ce1e | (not matched) |
  | CMatrixProxy_CharacterCameraBone | 0x14121a1a8 | 0x14043f6d0 / factory 0x14044b830 | 0xb5adaf2e | "Camera" |

  Bone names were found by running Jenkins lookup3 `hashlittle(name, len, 0)` over candidate strings; "Head" and "Camera" hit exactly [measured]. CameraBone vtable slots: 0x14045ab50 (dtor), 0x14044f630 GetMatrix(out) -> 0x140108e30(char, [proxy+0x20], out), 0x14044f6f0 GetPosition(out vec3) via char+0x1c0, 0x14044f7c0 IsValid. The proxy resolves its character in 0x14044f4c0.
- **For the VR mod, to get the head or camera bone world matrix from our own code** [inferred-static]: call `0x140108e30(char, 0xa877d9cc /*Head*/ or 0xb5adaf2e /*Camera*/, float out[16])` on the game thread, for example inside the 0x140878270 detour.
- For room-scale later: offsetting `char+0x1d8` directly would be undone by physics or animation each frame [hypothesis]. Moving the character should go through its movement or physics component (char+0x1c0 -> +0x138) rather than through the matrix.

## Live checks worth doing (for the live lane; I did not run anything)

1. Read `[char+0x208..0x210]` and compare it with the on-screen map position, or with the camera +0x104 minus a few metres, to confirm the world matrix offset.
2. Breakpoint or log 0x140878270: once per frame? Is the M translation near Max's Camera bone while on foot?
3. Call 0x140108e30 with 0xb5adaf2e and with 0xa877d9cc and compare both against M. That shows whether the "Camera" bone sits at the head or behind Max (behind is likely, since the third-person orbit is built from it [hypothesis]).

## Staging scripts added (~/github-backups/staging/mad-max/work/)

fnof.py (address -> pdata function bounds), rttivt.py (RTTI class name -> vtable and slots), vtname.py (vtable -> class name), riplea.py (rip-relative LEA references to an address), jhash.py (Jenkins lookup3 name-hash matcher).
