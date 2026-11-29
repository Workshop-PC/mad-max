# /gr 2026-11-29: public routes for "unlock all", a debug free camera, and the script-node API on our GOG build

Answers the open row "no dev console found (unlock-all route)". Everything below comes from public pages and
public source. None of it was run against the game.

## 1. A named-command route exists (cheat-table "function call handler")

- reverser69's **Mad Max 1.03 AOB cheat table (GOG and Steam)** has a "function call handler": you type a command
  name into a string field and press backtick, and the game runs it. The commands it lists include
  `unlock_all_upgrades`, `unlock_all_max_upgrades`, `unlock_all_vehicle_upgrades`, `force_enable_all`,
  `unlock_all_bios`, `enable_all_race_trophies`, `__specialcamera_freefly` / `__specialcamera_cancel` (a debug free
  camera: Shift fast, Space slow), `cam.activate.*` / `cam.deactivate.*` / `cam.switch.default` (rear view,
  binoculars, aim cameras), `set_time_day` / `set_time_night`, `storm.trigger`, `toggle_pause_game`,
  `debug_kill_everyone`. The author marks `ply.godmode.toggle` and `__TeleportToCamera` "not working so far".
  [reported] https://fearlessrevolution.com/viewtopic.php?t=15023 (information only; nothing downloaded).
- The FRAMED guide's own CT table (photo-mode camera range, FOV control, aspect, timeflow) has the same handler.
  [reported] https://framedsc.com/GameGuides/MadMax.htm
- [hypothesis] These are event names fired into the engine's event system (string -> lookup3 hash -> post). A free
  camera that the engine itself drives would be useful for culling tests (fly the camera, watch what pops), and
  `unlock_all_max_upgrades` covers the unlock-all need. **Next step (static, /pd):** search MadMax.exe and the XVM
  scripts for these strings, then find the native routine that takes a name and fires it.

## 2. The script-node API at GOG 2015-12-01 addresses (MadMaxFix, MIT)

MadMaxFix (https://github.com/Alexxlml/MadMaxFix, `src/fix.c`) supports exactly our build, "GOG 2015-12-01", image
base 0x140000000. It checks each hook byte for byte before installing it. [reported, from published source]

| What | GOG VA |
| --- | --- |
| Display-mode count / getter (hooked to fix the main-menu Settings screen) | `0x140F17DF0` / `0x140F17E10` |
| `GetScrapCrewReward` script node handler | `0x1402D1E90` |
| `GetTimeOffline` script node (its calls are used to check the helpers) | `0x1402D38D0` |
| FindVar(node, ctx, hash) | `0x140F79AC0` |
| GetData(node) | `0x140F78C40` |
| IsInt(var) | `0x140F74CE0` |
| Storage(data, var) | `0x140F74BA0` |
| FirePin(node, ctx, hash) | `0x140F79560` |
| A manager global (`+0xE08` = minutes the game was closed) | `0x141715B48` |

- The node handler signature is `uint64 (self, ctx, msgHash, r9)`. Input pin "in" = 0xC94BA74A, output "success" =
  0x1483175E. [reported]
- `0x141715B48` sits 8 bytes below our `R = *(void**)0x141715b50`. [hypothesis] It is one of the engine's run of
  global singletons (`0x141715b50`, `0x141715f90`, `0x141715fb8`, `0x141715ff8`).
- ⚠️ MadMaxFix is an `XInput9_1_0.dll` proxy, and so is theHunterCotW-VR. Our mod's loader should not use that
  name, or should chain-load it. [reported]

## 3. Name hashes: Jenkins lookup3

`hashlittle(name, seed 0)`, case-sensitive, reproduces "in" 0xC94BA74A, "success" 0x1483175E, **"Head" 0xa877d9cc
and "Camera" 0xb5adaf2e** (the two bone hashes in our dossier). [verified-numerically 2026-11-29, n=4] So any
bone, variable or event name can be hashed offline. The save-editor project
(https://github.com/Rick-Thompson/MadMax_Savegame_Editor_Project, `docs/HASHES.md`) states the same function for
this game.

## 4. A no-code fallback for unlock-all

The same save-editor project sets scrap to any value in a save and re-seals it (`resource.py scrap IN OUT N`,
"yes, in game"), and it is a browser tool. Enough scrap buys every upgrade. [reported] It also extracts the
archives, reads RTPC `.blo` files and disassembles the 843 `.xvmc` gameplay scripts with their literal debug names.
That gives an offline way to find where `unlock_all_*` and `__specialcamera_freefly` are defined. [reported]
