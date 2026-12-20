# ws_BASENOISE3: bench dmg_star base is not deterministic
Fact (FLICKER5 coder): `bench.py base dmg_star --commit c12de7c4d974a040b8ad5594c5fc3e97dc95aa02 --row FLICKER5` ended "two runs differ, not stored, 12 shots": 12 of 15 shots differ, the first at frame 60. Logs a.log and b.log were in build3ds/basesnap_fail/base_c12de7c4d/20261220-202032 of build3ds/wt/FLICKER5 (the worktree was removed by merge; if the folder is gone, run the base once and keep the failing dirs).
Work: find the producer of the difference to file, line, value (compare a.log and b.log: first differing log line, RNG, timer, audio, prefetch order, frame pacing; scenario kmr_20 battle, azahar_pic). Fix the cause in the game or the scenario (det switch), not the compare. Host test where reachable. Budget 4 Azahar starts; PM_ROW=BASENOISE3. Do not edit a base or test_budget.csv. Worktree BASENOISE3. Delete this page in the final commit.

## Round 1 result (merged 63ee66428b)
Two tool faults fixed: PM_PCWRAP and PC_HELD read unset under set -u (run_azahar.sh, cpu_pool.sh), base runs exited rc 2.
Repro (main 3616421d8): bench base dmg_star, two runs differ in 13 of 15 shots; first differing shot 0001_0_11.ppm at frame 60 (seq 61): readback hash 6228bc1b vs 600e83d7. Frame 40 shot equal, draws 93 equal.
Det step lines (switch detlog, pm_main.c:819) steps 1-117 equal in every field (keys, draws, iv, skip, interp_skip, aud, rng, noise, evict). First unequal step field: step 118 det_iv 6 vs 5 (after frame 60). Audio hash at f120 differs (cmds 1313 vs 1312).
Not checked (round 2): a frame-60 diff of the real draw inputs. Add a PMDL switch that prints, per frame, a hash of (a) each draw's vertex bytes, (b) each texture upload, (c) the colour/depth clear state; run twice with det and find the first frame and draw whose hash differs; then the producer (ROM/texture prefetch race nuPiReadRom, pointer-keyed order, uninitialised heap, walker thread). 3 rounds max for this cause; round 2 now.

## PARKED (BASENOISE5-7)
FACT: direct runs (sequential or parallel, shotsplit on) give equal hashes at all 15 shots (frame 60 = 600e83d7). Readback sync, partial DMA, bands: refuted.
FACT: only the `bench.py base` route differs (13 of 15 shots, first frame 60; once an all-zero shot at frame 120). Route difference: PM_AZ_EXCL=1 (exclusive slot), basebin 3dsx, no shotsplit.
OPEN: one direct pair with PM_AZ_EXCL=1 (build3ds/wt/BASENOISE7, branch at cde0b19fed). Restart when a battle-draw change needs the dmg_star byte gate.
