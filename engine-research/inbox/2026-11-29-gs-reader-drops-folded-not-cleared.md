# /gs 2026-11-29: six reader drops are folded into the dossier but still in the inbox

`gs-scan.sh` check 1 marks these STALLED: the modding lane committed to the dossier 4 days ago, after they landed.

- 2026-11-24-reader-job1-imports-settings.md
- 2026-11-24-reader-job1-render-path-and-public.md
- 2026-11-24-reader-job1-render-path-interim.md
- 2026-11-24-reader-job2-draw-frame-and-view.md
- 2026-11-24-reader-job3-head-rotation-player-hud.md
- 2026-11-24-reader-job4-first-person-camera.md

`engine-research/ENGINE-DOSSIER.md` names each of jobs 1-4 (and 5-6), so they look folded and only the drain was
missed `[inferred-static]`, judged by name matches only, not a line-by-line check. **For the owning lane:** check
each against the dossier, fold anything missing, then remove exactly these names (never by glob). Jobs 5 and 6 are not
flagged, because they are not older than the last dossier commit.
