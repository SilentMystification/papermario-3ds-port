# ws_SBK0: super block beam census (Haiku). Oracle SUPERBLK.
Objective: get the values of the super block beam draw on main. The beam is EFFECT_RADIAL_SHIMMER type 4 (FACT: SuperBlock.inc.c:453 calls :235 `fx_radial_shimmer(4, ..., 75)`). Counters C1..C12: none (census). No fix in this row.
Producer (FACT code read): radial_shimmer_appendGfx (src/effects/radial_shimmer.c:291): projection push :337, state list D_090039A8 :345, prim alpha = unk_24 :348, tile sizes :375-376, draw list D_09003830 :377 (24 triangles, 72 indices).
## Order
1. `sh 3ds/tools/wt_new.sh SBK0`. Work in build3ds/wt/SBK0. Use PM_ROW=SBK0 PM_LANE=SBK0. This PC has no `python`: put a python -> python3 link on PATH (bench.py, c0gate.py and nd_host_test.sh call `python`).
2. Edit 1, src/effects/radial_shimmer.c:322-325. Add a second switch `shimcen` in the same block. Before:
```
        if (pm_debug_has("orbdbg")) {
            pm_gbi_dbg_reg(NDN(D_09003830_36A590), 6);
```
After:
```
        if (pm_debug_has("shimcen")) /* SBK0 census: one line per draw call of the effect */
            pm_log("shimcen f%u k%d life %d left %d a %d x %d y %d s %d t0 %d %d t1 %d %d", pm_frame_count(), temp_s5, data->lifeTime, data->timeLeft,
                   data->unk_24, (int)(data->unk_10 * 1000.0f), (int)(data->unk_14 * 1000.0f), (int)(data->unk_1C * 100.0f),
                   (int)data->unk_30, (int)data->unk_40, (int)data->unk_38, (int)data->unk_48);
        if (pm_debug_has("orbdbg")) {
            pm_gbi_dbg_reg(NDN(D_09003830_36A590), 6);
```
3. Edit 2, same file, radial_shimmer_main after `data->unk_00 = arg0;` (:58): `{ extern int pm_debug_has(const char*); extern void pm_log(const char*, ...); if (pm_debug_has("shimcen")) pm_log("shimcen new k%d life %d", arg0, arg5); }`
4. Build (`PM_ROW=SBK0 PM_LANE=SBK0 sh 3ds/build.sh`), host tests (`sh 3ds/tools/nd_host_test.sh`, timeout 600000), `python 3ds/tools/c0gate.py <elf>` on the new ELF. Pass: build rc 0, host PASS, c0gate calls 0 interp 0 state 0.
5. Add 3ds/tools/azt.d/SBK0.json and 3ds/tools/bench.d/SBK0.json (copy the shape of azt.d/FXOPS.json and bench.d/FXOPS.json). Scenario and bench `sbk0_det`: debug `warp=sbk_56:0 story=ch0_toad_town pos=-50:0:275 padscript=@pad_sbk56.txt det shimcen loglevel=debug`, until `superblock: effects done`, cap 45, first_marker `warp: sbk_56 entry 0`, needs_picture false.
6. Run 1: `python 3ds/tools/bench.py run sbk0_det --row SBK0 --why "SBK0 beam census frames"`. Read H from `superblock: hit f<H>`. Read F0 and F1: the first and the last `shimcen f<F> k4` frame.
7. Add scenario and bench `sbk0_drec` to the same two files: the debug of sbk0_det plus `drec=<F0+4>:4:<S>`, S = (F1 - F0 - 8) / 3 (integer, at least 1). Same until and cap. Commit edits 1-2 and both json files in one commit.
8. Run 2: `python 3ds/tools/bench.py run sbk0_drec --row SBK0 --why "SBK0 beam draw records"`. drec.txt is in the shots folder next to the run log (3ds/run_azahar.sh:81).
9. Write build3ds/out/sbk0_report.txt in the worktree (not committed). Content, in this order: H, F0, F1; the shimcen lines of F0, of (F0+F1)/2 and of F1; the `shimcen new` lines; for each drec frame the draw count; every complete block (from `draw` to the next `draw`) with `n 72`; the output of `python 3ds/tools/drec_state.py census --all <drec.txt>`.
## Tests that decide
- Run 1 passes when the log has `superblock: hit`, `superblock: effects done` and at least one `shimcen f` line with k4.
- Run 2 passes when the log has 4 `drec frame` lines and drec.txt exists.
## Stop rule
- Budget: 2 Azahar runs, 1 more after a tool fault. No `superblock: hit` line, no `shimcen f` line with k4, or no drec.txt: stop. SendMessage the log path to the oracle (SUPERBLK). Do not diagnose.
- You may fix only a mechanical fault of steps 2-7 (a typo, a compile error of the census line).
## Hand-back
One SubagentHandback: commit hash, H, F0, F1, the path of sbk0_report.txt, the number of `n 72` blocks per drec frame. Do not delete this page (the oracle uses it for SBK1).
