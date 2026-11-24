# Decided

Answered, with the reason. Raised again only if it gets clearly worse.

### I-0001 · DUPLICATE · dev-archive/mmvr/src/mmvr.h
- **What:** About 11 lines match hard-reset/dev-archive/hrvr/src/hrvr.h, starting at line 21.
- **Where:** `from line 21`
- **Suggested fix:** If it is a shared helper, keep one copy and use it from both places.
- **Seen:** 2026-11-24
- **Verdict:** fix later: board row "[PD] mmvr/hrvr shared VR half (OpenXR thread, dxgi hooks, frame hand-off, log/ini) into one library both mods build from"
<!-- inspector {"id": "I-0001", "kind": "DUPLICATE", "path": "dev-archive/mmvr/src/mmvr.h", "detail": "hard-reset/dev-archive/hrvr/src/hrvr.h", "value": 11, "seen": "2026-11-24", "what": "About 11 lines match hard-reset/dev-archive/hrvr/src/hrvr.h, starting at line 21.", "fix": "If it is a shared helper, keep one copy and use it from both places.", "examples": ["from line 21"], "note": "", "session": "cb0b9f58-d6f0-4ecc-b9c1-1e4139ebf99c"} -->

### I-0002 · DUPLICATE · dev-archive/mmvr/src/mmvr_dxgi.cpp
- **What:** About 22 lines match hard-reset/dev-archive/hrvr/src/hrvr_dxgi.cpp, starting at line 3.
- **Where:** `from line 3`
- **Suggested fix:** If it is a shared helper, keep one copy and use it from both places.
- **Seen:** 2026-11-24
- **Verdict:** fix later: board row "[PD] mmvr/hrvr shared VR half (OpenXR thread, dxgi hooks, frame hand-off, log/ini) into one library both mods build from"
<!-- inspector {"id": "I-0002", "kind": "DUPLICATE", "path": "dev-archive/mmvr/src/mmvr_dxgi.cpp", "detail": "hard-reset/dev-archive/hrvr/src/hrvr_dxgi.cpp", "value": 22, "seen": "2026-11-24", "what": "About 22 lines match hard-reset/dev-archive/hrvr/src/hrvr_dxgi.cpp, starting at line 3.", "fix": "If it is a shared helper, keep one copy and use it from both places.", "examples": ["from line 3"], "note": "", "session": "cb0b9f58-d6f0-4ecc-b9c1-1e4139ebf99c"} -->

### I-0003 · PROBE-WIRED · dev-archive/mmvr/src/mmvr_frame.cpp
- **What:** 1 line of probe or diagnostic code sits in the working file (probe_on_present).
- **Where:** `139: probe_on_present(g_gdev);`
- **Suggested fix:** Move each probe to its own file behind a named switch; once it has answered its question, archive it.
- **Seen:** 2026-11-24
- **Verdict:** fix later: board row "true stereo" - mmvr_probe.cpp and its one call in mmvr_frame.cpp are archived when the per-eye draw lands (probe=0 by default until then)
<!-- inspector {"id": "I-0003", "kind": "PROBE-WIRED", "path": "dev-archive/mmvr/src/mmvr_frame.cpp", "detail": "", "value": 1, "seen": "2026-11-24", "what": "1 line of probe or diagnostic code sits in the working file (probe_on_present).", "fix": "Move each probe to its own file behind a named switch; once it has answered its question, archive it.", "examples": ["139: probe_on_present(g_gdev);"], "note": "", "session": "cb0b9f58-d6f0-4ecc-b9c1-1e4139ebf99c"} -->

### I-0004 · DUPLICATE · dev-archive/mmvr/src/mmvr_frame.cpp
- **What:** About 52 lines match hard-reset/dev-archive/hrvr/src/hrvr_frame.cpp, starting at line 12.
- **Where:** `from line 12`
- **Suggested fix:** If it is a shared helper, keep one copy and use it from both places.
- **Seen:** 2026-11-24
- **Verdict:** fix later: board row "[PD] mmvr/hrvr shared VR half (OpenXR thread, dxgi hooks, frame hand-off, log/ini) into one library both mods build from"
<!-- inspector {"id": "I-0004", "kind": "DUPLICATE", "path": "dev-archive/mmvr/src/mmvr_frame.cpp", "detail": "hard-reset/dev-archive/hrvr/src/hrvr_frame.cpp", "value": 52, "seen": "2026-11-24", "what": "About 52 lines match hard-reset/dev-archive/hrvr/src/hrvr_frame.cpp, starting at line 12.", "fix": "If it is a shared helper, keep one copy and use it from both places.", "examples": ["from line 12"], "note": "", "session": "cb0b9f58-d6f0-4ecc-b9c1-1e4139ebf99c"} -->

### I-0005 · DUPLICATE · dev-archive/mmvr/src/mmvr_main.cpp
- **What:** About 23 lines match hard-reset/dev-archive/hrvr/src/hrvr_main.cpp, starting at line 16.
- **Where:** `from line 16`
- **Suggested fix:** If it is a shared helper, keep one copy and use it from both places.
- **Seen:** 2026-11-24
- **Verdict:** fix later: board row "[PD] mmvr/hrvr shared VR half (OpenXR thread, dxgi hooks, frame hand-off, log/ini) into one library both mods build from"
<!-- inspector {"id": "I-0005", "kind": "DUPLICATE", "path": "dev-archive/mmvr/src/mmvr_main.cpp", "detail": "hard-reset/dev-archive/hrvr/src/hrvr_main.cpp", "value": 23, "seen": "2026-11-24", "what": "About 23 lines match hard-reset/dev-archive/hrvr/src/hrvr_main.cpp, starting at line 16.", "fix": "If it is a shared helper, keep one copy and use it from both places.", "examples": ["from line 16"], "note": "", "session": "cb0b9f58-d6f0-4ecc-b9c1-1e4139ebf99c"} -->

### I-0006 · DUPLICATE · dev-archive/mmvr/src/mmvr_xr.cpp
- **What:** About 144 lines match hard-reset/dev-archive/hrvr/src/hrvr_xr.cpp, starting at line 3.
- **Where:** `from line 3`
- **Suggested fix:** If it is a shared helper, keep one copy and use it from both places.
- **Seen:** 2026-11-24
- **Verdict:** fix later: board row "[PD] mmvr/hrvr shared VR half (OpenXR thread, dxgi hooks, frame hand-off, log/ini) into one library both mods build from"
<!-- inspector {"id": "I-0006", "kind": "DUPLICATE", "path": "dev-archive/mmvr/src/mmvr_xr.cpp", "detail": "hard-reset/dev-archive/hrvr/src/hrvr_xr.cpp", "value": 144, "seen": "2026-11-24", "what": "About 144 lines match hard-reset/dev-archive/hrvr/src/hrvr_xr.cpp, starting at line 3.", "fix": "If it is a shared helper, keep one copy and use it from both places.", "examples": ["from line 3"], "note": "", "session": "cb0b9f58-d6f0-4ecc-b9c1-1e4139ebf99c"} -->

### I-0008 · DUPLICATE · dev-archive/mmvr/src/mmvr_stereo.cpp
- **What:** About 12 lines match hard-reset/dev-archive/hrvr/src/hrvr_stereo.cpp, starting at line 77.
- **Where:** `from line 77`
- **Suggested fix:** If it is a shared helper, keep one copy and use it from both places.
- **Seen:** 2026-11-24
- **Verdict:** fix later: board row "[PD] mmvr/hrvr share their whole game-neutral VR half ... one library both mods build from"
<!-- inspector {"id": "I-0008", "kind": "DUPLICATE", "path": "dev-archive/mmvr/src/mmvr_stereo.cpp", "detail": "hard-reset/dev-archive/hrvr/src/hrvr_stereo.cpp", "value": 12, "seen": "2026-11-24", "what": "About 12 lines match hard-reset/dev-archive/hrvr/src/hrvr_stereo.cpp, starting at line 77.", "fix": "If it is a shared helper, keep one copy and use it from both places.", "examples": ["from line 77"], "note": "", "session": "cb0b9f58-d6f0-4ecc-b9c1-1e4139ebf99c", "verdict_value": 12} -->
