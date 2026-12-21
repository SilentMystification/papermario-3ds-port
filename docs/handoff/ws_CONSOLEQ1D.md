# ws_CONSOLEQ1D: console queue entry still ends on timeout with the \b fix installed

Worktree: `sh 3ds/tools/wt_new.sh CONSOLEQ1D main`. Haiku coder. Never touch the console (rule 3).
FACT: the N3DS runs main 13ad335f18 (log `ctrdk_from=8859_13ad335f18`, kit libs/ctr-devkit 3e4aa8f with the re_here \b fix). Entry 3 of the queue (build3ds/out/consoleq/pull_mim01_ring_det, `consoleq.py run`, scenario mim01_ring_det) ended `timeout 310 frames 90.0 s 0 files`.
FACT: the console log build3ds/out/consoleq/pull_mim01_ring_det/previous3.log (169 lines) holds `#155 shot 23 frame 280`. The manifest until is `shot \d+ frame 280\b` (build3ds/out/consoleq/mim01_ring_det.json).
FACT: the host unit consoleq_until passes with that pattern on a sample line.
Task: read the whole path to a file, line and value: consoleq.py manifest writer (JSON escaping of the backslashes), kit queue.c until matching (re_here, re_esc_match: does it support \d, how are the until string and the line compared, which lines does the game pass: pm_log.c:1013-1021 drain, log level, the line prefix `#155 `), and the entry end logic (what counts as seen). Fix each path that can cause it. Extend the host unit with the real manifest JSON and a line with the `#N ` prefix; the seeded fault must fail it. Do not run Azahar. Hand back once with the cause; delete this page in the commit.
