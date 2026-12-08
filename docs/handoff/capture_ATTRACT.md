# capture_ATTRACT (Haiku): census runs that decide the attract faults (draft, oracle ATTRACT)
Worktree build3ds/wt/ATTRACT, branch ATTRACT. PM_ROW=ATTRACT PM_LANE=ATTRACT. Start: main.
Objective: get the census lines below. Do not fix code. Counter: none (diagnosis records only).
Budget: 1 build, 4 Azahar runs. A run that misses its until-line is a tool fault: stop and hand back the output path.
## Facts (code read)
- FACT: demo scene index 2 is isk_04 entry 5, index 13 is kkj_11 entry 8 (src/state_demo.c:38-43, :105-111).
- FACT: switch demoscene=<n> enters GAME_MODE_DEMO at scene n (3ds/src/pm_warp.c:1831-1836). Model: scenario thunder_box (azt_scenarios.json:4960).
- FACT: switch shadecen prints one line per frame with a shade count (3ds/src/nd_tex_set.c:550-560, called at 3ds/src/pm_gpu.c:3388).
- FACT: switch caplog prints one line per old-frame capture call (3ds/src/pm_main.c:333-345).
## Step 1: two scenarios and two benches (one commit). You may edit azt_scenarios.json and bench_defs.json for these 3 entries only.
Copy the thunder_box entry. Change only these fields:
1. attract_isk04_shade: debug `warp=kmr_03:0 story=ch0_toad_town demoscene=2 shadecen loglevel=debug`,
   first_marker `debug demo: enter GAME_MODE_DEMO at demo scene 2`, until `seamfix map tik_03_shape`, cap 45, needs_picture false.
2. attract_kkj11_shade: the same with `demoscene=13`, until `seamfix map arn_08_shape`.
3. btrans_stand_enc: use the existing scenario. Do not change it.
If an until-line does not come in 45 s, set the until-line to `shadecen f\d+` with a frame 600 later than the first marker frame. Note it in the commit.
## Step 2: runs (output to build3ds/out/, read the last 20 lines)
1. `sh 3ds/tools/nd_host_test.sh` PASS. `PM_LANE=ATTRACT sh 3ds/build.sh`.
2. `python 3ds/tools/bench.py run attract_isk04_shade --row ATTRACT --why "shaded Mario census isk_04"`.
3. `python 3ds/tools/bench.py run attract_kkj11_shade --row ATTRACT --why "shaded Peach census kkj_11"`.
4. `python 3ds/tools/bench.py run btrans_stand_enc --row ATTRACT --why "star wipe capture path on main"`.
## Step 3: extract (one script, output build3ds/out/attract_census.txt)
- From runs 2 and 3: every `shadecen` line. Sum each field: m1, ok, cond, nopal, loadfail, why3, nat, fb, why5, shnat, smean, img. Also the first 5 lines with nopal, loadfail, why3 or fb above 0.
- From run 4: every `caplog` line. Count the lines per `path` word (gpu2, cpu, skip, done) where the `wipe` field is above 0.
- From all runs: every line that has `sprnat`, `sprite: player sprite`, `mtx1:` or `romrace`.
## Stop and hand-back
Commit: `ATTRACT capture: scenarios and run records` (scenarios, benches, runs.jsonl). Keep this page.
One SubagentHandback to oracle ATTRACT: commit hash, run ids, the path build3ds/out/attract_census.txt and its sums.
