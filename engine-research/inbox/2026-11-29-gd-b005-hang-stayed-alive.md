# Gold Digger 2026-11-29: the hung b005 game stayed alive behind every later build

**The b005 game that hung was not gone when b006 started: it kept running, hung, for 73 minutes, until 12:39,
beside every build from b006 to b014.** [measured 2026-11-24]

- The collector's run card `runs/2026-11-24_12-39-08_Workshop_run.json`: `MadMax.exe` pid 13368 (the pid in
  `dev-archive/logs/2026-11-24-b005-hang-mmvr.log`), start 11:26:16, end 12:39:01, `seconds 4365`,
  `hung_longest_s 4125`, `peak_private_mb 3082`, `vr true` (its headset session was loaded), exit code 0xFFFFFFFF
  (ended by force).
- `runs.tsv` has 18 other MadMax.exe launches inside that window (11:33 to 12:32), b007 to b014.
- The notes (`notes/2026-11-24-true-stereo-first-run.md` line 52) say b005 was "ended by force", which is right, but
  that happened only at the end of the day, not before b006.

**Why it matters:** every measurement from b006 to b014 ran with a second, hung copy of the game holding about 3 GB
and a VR session of its own. That may count towards the results: the crashes in b007, b010, b012 and b014, the
"96 game frames skipped a busy eye" lines, the first-drawn eye falling back to the game camera. They are not
disproved, but the next stereo test (T2/T3 on the first board row) should be run with no other MadMax.exe alive, so
it can be told apart.

**Proposed board row** (`[PD]`): `mmplay.ps1` refuses to start, with one line, while a `MadMax.exe` is still running
(and names its pid); `mmquit.ps1` checks that the process is really gone at the end.

The driving hazard went into `KNOWN.md` (Hazards).

Note on the run card's `crashes` list: it names four dumps (22116, 24140, 27956, 9808) that belong to other
launches. The collector matches dumps by time only (BeG0nE idea filed); pid 13368 wrote no dump of its own.
