# 2026-11-24: true stereo works in the simulator, but it is not stable yet

Hands-off live session (/lm), GOG copy, no headset: checked with the OpenXR Simulator. Builds b001 to b013.

## What works

- The game runs with our `dxgi.dll` (b001), windowed 1280x720 with `/windowed /widthW=1280 /heightW=720` (the screen
  does not change), with motion blur, post effects, heat haze and edge fade switched off on the same command line.
- Driving it unattended: staging `tools/mmplay.ps1` (launch to gameplay from the RESUME GAME save), `tools/mmquit.ps1`
  (out through the game's own menus), `tools/mmkeys.py` (keys sent to the game window), `tools/simshot.py` (a picture
  of both eyes from the simulator and a left/right disparity verdict).
- The VR pipe (b002): OpenXR runs on its own device and thread, the game's picture reaches both eyes, 60 fps.
- **True stereo (b010):** the game draws its whole frame twice per frame, once per eye, each time with that eye's
  camera. Measured in the simulator: 0 px disparity far away, 4-5 px up close, so the eyes really differ. It ran for
  over 4 minutes. b012 adds each eye's full head pose (rotation and position) and its own off-axis field of view.

## The finding that unblocked it

Every build that touched the game's graphics device from another thread hung the game (b005, b008, b009). The game
creates its device without multithread protection. Turning protection on (`mt_protect=1`) fixed every hang.

## What is still wrong

- The second eye picks up leftovers from the first draw: it is darker, has white patches, and the car can appear
  twice (b012).
- Crashes: at `MadMax.exe+0x8bda8d` when a menu opens with two draws per frame (b007, b010), and at `+0xf28a8a` in
  gameplay about 5.5 minutes in (b012). Crash dumps stay on this PC (they are too large and private for GitHub).
- Workaround to quit: set `stereo_draws=1` in `mmvr\mmvr.ini` (it is re-read while running), wait 3 s, then quit.
- The BeG0nE jitter reports showed "0.00 camera writes" because the mod never told the recorder when it wrote the
  camera. Fixed in the source after b013 (built, not yet run).

## Closed by force

- b005, b008, b009 hung and were ended by force; b007, b010, b012 crashed by themselves. The rest were quit through
  the game's menus.

## Next

Make the second draw clean: either save and restore what DrawFrame keeps from one call to the next, or repeat only
the scene passes inside one DrawFrame. The reader's job 5 looks into both. See the board row.
