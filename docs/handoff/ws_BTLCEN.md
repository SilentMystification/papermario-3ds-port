# ws_BTLCEN (Haiku): census of the battle entry and exit steps at the main tip (after BTLPF, BTLSTG, COINTEX2)
Worktree build3ds/wt/BTLCEN, branch BTLCEN, from main. PM_ROW=BTLCEN PM_LANE=BTLCEN. No source edit. Counter: none (census row).
Objective: the numbers that pick the next battle lag page. Output only: run records and the xfer lines below.
## Facts (record and code read, main 9d5f91f8ef)
- Before the 3 fixes, xfer_battle_enc at 2a9f7e681 (FACT runs.jsonl:8451): xfer_max_ms 27.2, xfer_init_ms 22.7, xfer_rom_n 107, xfer_dr_n 100,
  xfer_dr_ms 30.5, xfer_dec_ms 2.2, xfer_wmax_ms 5.7.
- xfer_bexit_enc at 2a9f7e681 passed in 37 s and 39 s (FACT runs.jsonl:8455, 8456). Its bench has no log_metrics: read the log lines.
- Log lines (FACT 3ds/src/pm_xfer.c): xfer5 per step (:135, `w`, `dr`, `au`, `dec`), xfer6 per step (rom, yay, tex, mdl, dlc), xfer8 per step (:137),
  xfer4 summary (:138, o/c/n/t = count/max ms/over 34 ms), xfer9 bexit spawn_drops (:141), xfer7 top callers (:150).
- Both benches are speed normal (FACT bench_defs.json), so one list run is valid: caps 30 s and 45 s.
## Steps
1. `git worktree add build3ds/wt/BTLCEN -b BTLCEN main`; in the worktree `git submodule update --init libs/ctr-devkit`.
2. `PM_ROW=BTLCEN PM_LANE=BTLCEN sh 3ds/build.sh > build3ds/out/btlcen_build.txt 2>&1` (foreground, timeout 600000).
3. `python3 3ds/tools/bench.py run xfer_battle_enc,xfer_bexit_enc --row BTLCEN --why "BTLCEN: battle entry and exit census after BTLPF, BTLSTG, COINTEX2" > build3ds/out/btlcen_run.txt 2>&1`
   (foreground, timeout 600000). 2 Azahar starts.
4. From each run log (log_path in the record) write to build3ds/out/btlcen_lines.txt: every line that starts with `xfer` (after the `#<seq> ` tag).
5. Commit 3ds/logs/perf/runs.jsonl and 3ds/logs/test_budget.csv. Delete this page in the same commit.
## Pass
- Both runs end `log_pass`. btlcen_lines.txt has the xfer4 and xfer7 lines of `battle` and of `bexit`.
## Stop
- A run fails or times out: no second try. Hand back the last 20 lines of that run log. Budget: 3 Azahar starts.
- Do not edit code, benches or scenarios. Do not diagnose: the oracle writes the next page from the lines.
## Hand-back (one SubagentHandback)
1. `BTLCEN <tip>: xfer_battle_enc max <a> init <b> rom <c> dr <d>/<e> ms (was 27.2 / 22.7 / 107 / 100/30.5).`
2. The xfer4 and xfer7 lines of battle and bexit, verbatim. The xfer5 and xfer6 lines of the longest step of each, verbatim.
3. The path build3ds/wt/BTLCEN/build3ds/out/btlcen_lines.txt. One short last line.
