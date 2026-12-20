# ws_CONSOLEQ1C: console queue entry ends on timeout though the until-line is in the log

Worktree: `sh 3ds/tools/wt_new.sh CONSOLEQ1C`. Haiku coder. Never touch the console (rule 3).

FACT: the N3DS ran main 08cc3bbef5. `consoleq.py run` queued entry mim01_ring_det twice.
Queue pull: entry 1 `timeout 119 frames 30.0 s 0 files`; entry 2 `timeout 292 frames 90.2 s 0 files`.
FACT: the console log `build3ds/out/consoleq/pull_mim01_ring_det/previous.log` (161 lines) holds
`#155 shot 23 frame 280`, so the until-line `shot \d+ frame 280\b` was written.
FACT: `0 files` collected although the manifest names files.

Task: read `3ds/tools/consoleq.py`, the queue hooks (`pm_log.c` drain, `pm_main.c` frame) and
`devupdate.py`/devkit queue code. Find to a file, line and value why (1) the until-line did not end the entry,
(2) no file was collected, (3) entry 1 stopped at 119 frames (30.0 s: BOOT_S or cap?). Fix each path.
Add a host test (feed `previous.log` as input to the until-matcher; seeded fault fails).
Gate: build, host tests, c0gate. No Azahar run needed. Commit, delete this page in the commit, hand back once.
