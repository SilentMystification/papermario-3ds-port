# ws_MEMCUT (Haiku): the live log ring is 128 KB, not 256 KB (static RAM margin on the O3DS XL)
Worktree build3ds/wt/MEMCUT, branch MEMCUT, from main. PM_ROW=MEMCUT PM_LANE=MEMCUT. Counter: memcheck margin o3ds_xl (C1 to C12 stay 0).
Objective: memcheck margin 18 KB -> about 146 KB (GUESS: static -128 KB, page rounding +-4 KB).
## Facts (code read, main 9d5f91f8ef)
- memcheck at eb6a5ba9eb: `static 21968 margin 18 device o3ds_xl OVER`; `.bss.ring 256 KB pm_log.o` is in the 10 largest (FACT build3ds/out/ship_build.txt:74-87).
  Below 0 KB the ROM does not fit in applet mode (memcheck.py). The last merges took 4 to 20 KB each (FACT commit messages BTLPF, BTLSTG, COINTEX2).
- 3ds/src/pm_log.c:22 `#define RING 262144u` is the only size. ring[] (:44) feeds only the live socket (live_pump :98-125, reconnect replay :181). The file is LF.
  log.txt (fb) and the bottom console do not read it. Every index is `% RING` (:87, :109), so any power of two is valid.
- An overrun sends `#live gap <n> bytes` and goes on (:100-105): no line of log.txt is lost. No host test reads RING (grep 3ds/tests, 3ds/tools).
## Edit (one line, 3ds/src/pm_log.c:22)
Before: `#define RING 262144u /* LOGX1: 256 KB, a power of two (index = count % RING) */`
After:  `#define RING 131072u /* LOGX1: 128 KB, a power of two (index = count % RING); MEMCUT: 256 KB cost the O3DS XL static margin */`
Edit only that line. Do not change SLOTS, LINE_MAX or the fb size.
## Steps
1. `git worktree add build3ds/wt/MEMCUT -b MEMCUT main`; in the worktree `git submodule update --init libs/ctr-devkit`.
2. Edit. `PM_ROW=MEMCUT PM_LANE=MEMCUT sh 3ds/build.sh > build3ds/out/memcut_build.txt 2>&1` (foreground, timeout 600000). Read the `memcheck:` lines.
3. `sh 3ds/tools/nd_host_test.sh > build3ds/out/memcut_host.txt 2>&1` (timeout 600000). Last line must say PASS.
4. `python3 3ds/tools/c0gate.py build3ds/lane-MEMCUT/pm_3ds.elf` must print calls 0 interp 0 state 0.
5. `python3 3ds/tools/bench.py base spot_mac01_drec --commit $(git merge-base HEAD main) --row MEMCUT`, then
   `python3 3ds/tools/bench.py run spot_mac01_drec --row MEMCUT --why "MEMCUT: log ring size, no draw change"`, then
   `python3 3ds/tools/bench.py cmp spot_mac01_drec --row MEMCUT`. Output to build3ds/out/memcut_bench.txt.
6. Commit pm_log.c, then the tool output (runs.jsonl, test_budget.csv). Delete this page in the last commit.
## Gate (pass, all exact)
- memcheck: `.bss.ring 128 KB pm_log.o` (or ring leaves the top 10) and margin at least 140 KB. A smaller rise: stop.
- host PASS. c0gate 0 / 0 / 0. spot_mac01_drec cmp byte-equal (expected: no difference; the ring is not on the draw path).
## Stop
- Any gate fails, a base run fails, or budget 4 Azahar starts is spent: hand back with the output path. Do not change other buffers.
## Hand-back (one SubagentHandback)
`MEMCUT <tip>: memcheck static <a> margin <b> (was 21968 / 18); host PASS; c0gate 0/0/0; spot_mac01_drec <n>/<n> byte-equal.` One short last line.

## Handoff (MEMCUT2)
- Ring commit: 2e1674bff1 (pm_log.c RING 131072u). Gates done: memcheck static 21840 margin 146; host PASS; c0gate 0/0/0.
- Tool fixes: 6e11568faa, 22e14d6074 (run scripts from main), 7c800cef1f (slot options.ini copy from user sdmc).
- Gate left: base, run, cmp spot_mac01_drec byte-equal. Blocker: bench.py:2084 slot regex on log_path (no slot in record); waits for BASESLOT.
- Commands: PM_ROW=MEMCUT2 PM_LANE=MEMCUT2 python3 3ds/tools/bench.py base spot_mac01_drec --commit $(git merge-base HEAD main) --row MEMCUT2; then bench.py run spot_mac01_drec --row MEMCUT2 --why "MEMCUT ring 128 KB"; then bench.py cmp spot_mac01_drec --row MEMCUT2.
- Then delete docs/handoff/ws_MEMCUT.md in the last commit.
