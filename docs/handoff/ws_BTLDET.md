# ws_BTLDET (Haiku): the battle exit byte bench xfer_bexit_det runs at turbo speed, so its base completes
Worktree build3ds/wt/BTLDET, branch BTLDET, from main. PM_ROW=BTLDET PM_LANE=BTLDET. Counter: none (tool row; C1 to C12 are 0 on main).
Objective: `bench.py base xfer_bexit_det` stores a base (2 equal runs). Today no battle path has a byte gate.
## Facts (code and record read, main 9d5f91f8ef)
- 4 base runs of xfer_bexit_det failed (FACT 3ds/logs/perf/runs.jsonl lines 8459, 8460, 8495, 8496: `fail:1`, wall_s 46.0, speed normal).
- The cause is the cap: test_budget.csv row BTLLAG2 10:44:11 ends `timeout (45 s)` (FACT). The until line `shot \d+ frame 600\b` never came.
- The same scene without det (xfer_bexit_enc) needs 37 s and 39 s to its until line (FACT runs.jsonl 8455, 8456). det runs serial (pm_main.c:599 lp_serial).
- The cap max is 45 s (CLAUDE.md rule 3). Speed turbo adds `-F` to the Azahar start (FACT bench.py:1019-1020). base reads the speed from
  bench_defs.json of your tree (bench.py:2222 base_run passes speed=None, cmd_run takes bd["speed"], bench.py:1400).
- Other det benches run turbo already (FACT bench_defs.json: nok11_det, fx_direct_det, fb_mac01_det_pic, lava_piranha_det).
## Edit (one line, 3ds/tools/bench_defs.json:7280, the entry "name": "xfer_bexit_det")
Before: `      "speed": "normal",`  After: `      "speed": "turbo",`
Edit only that line. Do not edit azt_scenarios.json (the scenario has no -Turbo argument; adding one gives SPEED CONFLICT, bench.py:1013).
## Steps
1. `git worktree add build3ds/wt/BTLDET -b BTLDET main`; in the worktree `git submodule update --init libs/ctr-devkit`.
2. Make the edit. Commit it alone.
3. `python3 3ds/tools/bench.py base xfer_bexit_det --commit $(git merge-base HEAD main) --row BTLDET > build3ds/out/btldet_base.txt 2>&1`
   (foreground, timeout 600000). It builds the merge-base once and runs the bench twice. Read the last 20 lines.
4. Commit 3ds/logs/perf/runs.jsonl and 3ds/logs/test_budget.csv (tool output) with the gate line in the message.
## Gate (pass)
- btldet_base.txt shows the base stored for xfer_bexit_det: 2 runs, both matched the until line, the two runs equal (2 shots each, frames 580 and 600).
- No host test or c0gate: the row changes no source file.
## Stop
- A run times out again, or the two runs differ: stop. Do not change the cap, the scenario or the shot window. Hand back the path of
  btldet_base.txt and the last 20 lines of each run log (the path is in the run record, log_path).
- Budget: at most 4 Azahar starts in this row.
## Hand-back (one SubagentHandback)
`BTLDET <tip hash>: xfer_bexit_det base <stored|failed> at <merge-base 9 chars>, runs <n>, wall_s <a>/<b>, shots <n>/<n>.` Then one short last line.
