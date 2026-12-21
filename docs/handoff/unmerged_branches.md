# Unmerged branches and dirty worktrees (PIPE8)

Default: delete after 7 days (until 2026-12-28). Not deleted: an unmerged branch or a worktree with uncommitted files. Running agents kept: PIPE7, FLKRX2, PIPE8. Dates are commit dates (FACT, git log).

## Unmerged branches

| Branch | Last commit | Ahead of main | Subject | Worktree |
|---|---|---|---|---|
| AZREUSE | 2026-12-14 | 3 | AZWARM2: handoff section in ws_AZREUSE (warm path not yet proven; firs | AZREUSE |
| BASENOISE3B | 2026-12-20 | 1 | BASENOISE3B: PMDL dhash dump (frames 56-64): FNV of GPU spans at frame | BASENOISE3B |
| BASENOISE5 | 2026-12-20 | 1 | BASENOISE5: shotsplit switch in dump_shot (second DMA copy, 0x5A rows, | BASENOISE5 |
| BASENOISE6 | 2026-12-20 | 1 | BASENOISE5: shotsplit switch in dump_shot (second DMA copy, 0x5A rows, | BASENOISE6 |
| BASENOISE7 | 2026-12-20 | 1 | BASENOISE5: shotsplit switch in dump_shot (second DMA copy, 0x5A rows, | BASENOISE7 |
| BTLCEN | 2026-12-14 | 1 | BTLCEN: budget record after two failed Azahar starts (xfer_battle_enc  | BTLCEN |
| DISKGC | 2026-12-14 | 5 | DISKGC: nd_host_test.sh keeps the newest 2 hostkey_ folders (each hold | DISKGC |
| FIREFX | 2026-12-14 | 3 | FIREFX round 2: findings for (a) candle walker table, (b) fireplace co | FIREFX |
| FIREFX2 | 2026-12-14 | 4 | FIREFX2: tmplog probe (debug word, one line per new template key), han | FIREFX2 |
| FIREFX3 | 2026-12-16 | 5 | FIREFX3: t1chk probe (switch t1chk, 60 lines) in dual_bind, the unit 1 | FIREFX3 |
| FIREFX4 | 2026-12-16 | 1 | FIREFX4: candle combine host test | FIREFX4 |
| FLICKER2 | 2026-12-16 | 2 | FLICKER2: bench records for flk_nok02_ndm and flk_tik_btl_ndm (both eq | FLICKER2 |
| FLICKER3 | 2026-12-17 | 1 | FLICKER3: scenario and bench flk_tik_btl_det (tik_01 battle BTL_TIK2_F | FLICKER3 |
| FLICKER3C | 2026-12-17 | 4 | runs: FLICKER3C flk_tik_btl_det1 drec run (drec 240-279 every frame, c | FLICKER3C |
| FLICKER4 | 2026-12-18 | 7 | FLICKER4: runs.jsonl (flk_tik01_blk_det, flk_tik01_blk_mv_det) | FLICKER4 |
| HOSTD2 | 2026-12-21 | 1 | Host test: write the rc of a failing unit | HOSTD2 |
| INTERP | 2026-12-16 | 2 | runs.jsonl: INTERP gate runs (hudfb_drec 2/2 equal, spot_mac01_fps60_d | INTERP |
| lane-c | 2026-10-22 | 1 | SWEEP: runner, cutscene tour, credits, manual boss launcher list (work | /home/andrew/Documents/GitHub/papermario-3ds-port-laneC |
| MENULAG2 | 2026-12-16 | 3 | MENULAG2: bench rows | MENULAG2 |
| MENULAG3 | 2026-12-16 | 5 | MENULAG3: bench rows (stereo_l 40/40, stereo_r 40/40, skip 0) | MENULAG3 |
| RUINSBG | 2026-12-14 | 4 | RUINSBG: rbgsky marker on the Dry Dry Ruins background set (world.c, d | RUINSBG |
| SBK1old | 2026-12-13 | 1 | SBK1o: scenario files | SBK1old |
| SEWERDIM | 2026-12-17 | 5 | SEWERDIM2: runs.jsonl records for pair 2 (bench tool record) | SEWERDIM |
| TOOLDET4 | 2026-12-17 | 1 | TOOLDET4: bench base spot_mac01_det runs from the tool at c4e44e6811 ( | TOOLDET4 |
| TOOLDET8 | 2026-12-17 | 1 | TOOL FIX nd_host_test.sh: a HOSTSEL CACHECHECK FAIL line names the uni | TOOLDET8 |
| TUTAPP | 2026-12-14 | 6 | TUTAPP: handoff section (cause status, counter, gate values, next step | TUTAPP |
| TUTFADE | 2026-12-14 | 4 | tool fault, BASESLOT fix: copy run_azahar.sh, az_slot.sh, bench.py fro | TUTFADE |
| WAKE60 | 2026-12-13 | 1 | runs.jsonl: WAKE60 bench runs (cmp 0/12 byte-equal, gate not passed) | WAKE60 |
| WIDEFS | 2026-12-14 | 6 | tool fault, BASESLOT fix: copy run_azahar.sh, az_slot.sh, bench.py fro | WIDEFS |

## Worktrees with uncommitted files (kept)

| Worktree | Branch | Merged into main | Tracked dirty | Untracked | Last commit | Subject |
|---|---|---|---|---|---|---|
| ASSETS4 | ASSETS4 | Y | 0 | 1 | 2026-12-17 | ASSETS S4: runs.jsonl and budget from the second failed base run (base |
| ASSETS5 | ASSETS5 | Y | 1 | 1 | 2026-12-21 | Merge main into ASSETS5 (pipeline fixtures, kit gitlink) |
| AZOOM | AZOOM | Y | 1 | 0 | 2026-12-14 | AZOOM: run_azahar.sh azah_find skips pid 0 (flatpak ps pid 0 while sta |
| AZREUSE | AZREUSE | N | 2 | 0 | 2026-12-14 | AZWARM2: handoff section in ws_AZREUSE (warm path not yet proven; firs |
| AZVK | AZVK | Y | 2 | 0 | 2026-12-14 | AZVK: run_azahar.sh starts Azahar with the slot XDG dirs (flatpak --en |
| BASECHK | BASECHK | Y | 0 | 1 | 2026-12-18 | BASECHK: bench.py: the seeded CHECK_PURE False fault removes the other |
| BASENOISE | BASENOISE | Y | 2 | 0 | 2026-12-16 | det: no wall-clock pace and SYNCDRAW frame begin under det |
| BASENOISE3B | BASENOISE3B | N | 2 | 1 | 2026-12-20 | BASENOISE3B: PMDL dhash dump (frames 56-64): FNV of GPU spans at frame |
| BASENOISE4 | BASENOISE4 | Y | 0 | 1 | 2026-12-20 | Goal page BASENOISE4 |
| BASENOISE5 | BASENOISE5 | N | 1 | 1 | 2026-12-20 | BASENOISE5: shotsplit switch in dump_shot (second DMA copy, 0x5A rows, |
| BASENOISE6 | BASENOISE6 | N | 2 | 1 | 2026-12-20 | BASENOISE5: shotsplit switch in dump_shot (second DMA copy, 0x5A rows, |
| BASENOISE7 | BASENOISE7 | N | 1 | 1 | 2026-12-20 | BASENOISE5: shotsplit switch in dump_shot (second DMA copy, 0x5A rows, |
| BASESLOT | BASESLOT | Y | 1 | 0 | 2026-12-14 | runs.jsonl: BASESLOT base runs (isk01_cgfx_drec, spot_mac01_drec at 3d |
| BCT1 | BCT1 | Y | 0 | 1 | 2026-12-21 | post_merge: cold audit once a day or on a cache input change, not per  |
| BENCHRACE | BENCHRACE | Y | 470 | 0 | 2026-12-13 | BENCHRACE: a shot frame waits for the previous frame's GPU work at the |
| BOX0 | BOX0 | Y | 468 | 0 | 2026-12-13 | BOX0: shiver box census (shivcen log lines, shiv_isk09_drec and shiv_k |
| BTLDET | BTLDET | Y | 1 | 0 | 2026-12-14 | oracle: page ws_MEMCUT (live log ring 128 KB, static RAM margin) |
| CACHEFAIL | CACHEFAIL | Y | 0 | 1 | 2026-12-21 | Host runner: a failing unit no longer kills its own rc bookkeeping (se |
| DESYNC | DESYNC | Y | 467 | 0 | 2026-12-10 | nd_rec: memo key leaves out the prim and env colour a record sets (a h |
| DETDOOR | DETDOOR | Y | 0 | 1 | 2026-12-17 | DETDOOR: pane diagnosis run (drec frames 229-231: 210 draws, no RM wor |
| DIM2 | DIM2 | Y | 0 | 1 | 2026-12-17 | ws_WINDOWS: trim to 40 lines. |
| FIREFX | FIREFX | N | 1 | 0 | 2026-12-14 | FIREFX round 2: findings for (a) candle walker table, (b) fireplace co |
| FIREFX2 | FIREFX2 | N | 1 | 0 | 2026-12-14 | FIREFX2: tmplog probe (debug word, one line per new template key), han |
| FIREFX5 | FIREFX5 | Y | 1 | 0 | 2026-12-16 | FIREFX5: gate runs record (spot_mac01_det 6/6 byte-equal) |
| FLICKER2 | FLICKER2 | N | 1 | 0 | 2026-12-16 | FLICKER2: bench records for flk_nok02_ndm and flk_tik_btl_ndm (both eq |
| FLICKER3 | FLICKER3 | N | 2 | 1 | 2026-12-17 | FLICKER3: scenario and bench flk_tik_btl_det (tik_01 battle BTL_TIK2_F |
| FLICKER3C | FLICKER3C | N | 1 | 1 | 2026-12-17 | runs: FLICKER3C flk_tik_btl_det1 drec run (drec 240-279 every frame, c |
| FLICKER4 | FLICKER4 | N | 1 | 1 | 2026-12-18 | FLICKER4: runs.jsonl (flk_tik01_blk_det, flk_tik01_blk_mv_det) |
| HITCHTEST | HITCHTEST | Y | 0 | 1 | 2026-12-20 | HITCHTEST: transition counter budget. 3ds/tools/xfer_budget_test.py pa |
| HOSTD1 | HOSTD1 | Y | 0 | 1 | 2026-12-21 | Host test: per-run folders so parallel runs do not collide |
| HOSTD2 | HOSTD2 | N | 0 | 1 | 2026-12-21 | Host test: write the rc of a failing unit |
| HOSTSPEED | HOSTSPEED | Y | 2 | 3 | 2026-12-21 | Merge branch 'main' into HOSTSPEED |
| IMOV1 | IMOV1 | Y | 469 | 0 | 2026-12-13 | IMOV1 gate: delete goal page ws_IMOV1 (gate passed: icopy, c0gate call |
| IMOV2 | IMOV2 | Y | 467 | 0 | 2026-12-13 | IMOV2 gate: delete goal page ws_IMOV2 (gate passed: host PASS, icopy 2 |
| IMOV3 | IMOV3 | Y | 469 | 0 | 2026-12-13 | IMOV3 gate: delete goal page ws_IMOV3 (fxparts_drec 2/2 byte-equal, c0 |
| INTERP | INTERP | N | 1 | 0 | 2026-12-16 | runs.jsonl: INTERP gate runs (hudfb_drec 2/2 equal, spot_mac01_fps60_d |
| INTERP10 | INTERP10 | Y | 0 | 1 | 2026-12-17 | INTERP10: message box background scroll interpolated at 60 fps. pm_scr |
| INTERP11 | INTERP11 | Y | 0 | 1 | 2026-12-20 | Goal page INTERP11 |
| INTERP4 | INTERP4 | Y | 1 | 0 | 2026-12-16 | INTERP4: gate run pipe_curl_interp 1 (timeout 25 s, no ivtx line, resu |
| JINGLE | JINGLE | Y | 467 | 0 | 2026-12-09 | JINGLE: HOME banner tune = the chapter song |
| JINGLEFIX | JINGLEFIX | Y | 467 | 0 | 2026-12-10 | JINGLEFIX: factor from the BGM data. tools/bgm_len.py walks the 76_310 |
| KAMEK1 | KAMEK1 | Y | 0 | 1 | 2026-12-17 | runs.jsonl: ASSETS4B runs |
| KAMEK2 | KAMEK2 | Y | 1 | 1 | 2026-12-18 | KAMEK2 runs: kamek_drec runs 1 and 2 (runs.jsonl) |
| KITKEY | KITKEY | Y | 0 | 1 | 2026-12-20 | KITKEY gate: delete goal page (basebin prebuild of 84ffb66300 ready; p |
| MEMCUT | MEMCUT | Y | 1 | 0 | 2026-12-14 | MEMCUT: run_azahar.sh from main (tool fault, AZOOM fix: azah_find skip |
| MENULAG2 | MENULAG2 | N | 1 | 0 | 2026-12-16 | MENULAG2: bench rows |
| MENULAG3 | MENULAG3 | N | 1 | 0 | 2026-12-16 | MENULAG3: bench rows (stereo_l 40/40, stereo_r 40/40, skip 0) |
| PCLOAD | PCLOAD | Y | 0 | 1 | 2026-12-20 | PCLOAD: clean_cache.sh skips a worktree on branch main (WINBG2 was lis |
| PIPE3C | PIPE3C | Y | 2 | 1 | 2026-12-21 | Merge branch 'main' into PIPE3C |
| PIPE3E | PIPE3E | Y | 2 | 1 | 2026-12-21 | PIPE3E S6: pipeline seed list drops nofetch (its fetch step is gone fr |
| PIPE4 | PIPE4 | Y | 1 | 1 | 2026-12-21 | merge_row: the gate never hangs on a submodule clone (PIPE4 hang fix) |
| PIPE5 | PIPE5 | Y | 1 | 1 | 2026-12-21 | PIPE5: host unit costs, final numbers (src-only 4 s and 10 s, fresh wo |
| PUSHBUILD | PUSHBUILD | Y | 467 | 0 | 2026-12-09 | Revert "HOME title: smdh NAME and DESCRIPTION 'Paper Mario 64 3DS' (bo |
| PUSHFX | PUSHFX | Y | 0 | 1 | 2026-12-21 | Merge main into FORESTFX (pipetest and kitguard fixture fixes) |
| ROOTOWN | ROOTOWN | Y | 0 | 1 | 2026-12-20 | ROOTOWN: docker runs no longer leave root-owned files in the project.  |
| RUINSBG | RUINSBG | N | 3 | 0 | 2026-12-14 | RUINSBG: rbgsky marker on the Dry Dry Ruins background set (world.c, d |
| SBK0 | SBK0 | Y | 467 | 0 | 2026-12-13 | SBK0: record runs 4 (sbk0_det, pass: H 524) and 5 (sbk0_drec, 4 drec f |
| SBK1 | SBK1 | Y | 467 | 1 | 2026-12-13 | SBK1: runs.jsonl |
| SBK1old | SBK1old | N | 0 | 1 | 2026-12-13 | SBK1o: scenario files |
| SBK2 | SBK2 | Y | 467 | 0 | 2026-12-13 | SBK2 texwin gate: fxparts_drec 2/2 and hudfb_drec 2/2 byte-equal to ba |
| SEAM1 | SEAM1 | Y | 0 | 1 | 2026-12-17 | runs.jsonl: ASSETS4B runs |
| SEAM2 | SEAM2 | Y | 0 | 1 | 2026-12-17 | SEAM2: decal bias world-shift math host test (nd_decal_test.c) |
| SEWERDIM | SEWERDIM | N | 0 | 1 | 2026-12-17 | SEWERDIM2: runs.jsonl records for pair 2 (bench tool record) |
| TOOLDET | TOOLDET | Y | 2 | 1 | 2026-12-16 | TOOLDET: revert the graphics_api=0 fallback (software run: game log si |
| TOOLDET11 | TOOLDET11 | Y | 1 | 1 | 2026-12-18 | TOOLDET11: pm_gpu.c frame diag lines for frames 195..210: C3D_FrameBeg |
| TOOLDET4 | TOOLDET4 | N | 0 | 1 | 2026-12-17 | TOOLDET4: bench base spot_mac01_det runs from the tool at c4e44e6811 ( |
| TOOLDET7 | TOOLDET7 | Y | 0 | 1 | 2026-12-17 | ws_TOOLDET7: PM_GAPI=0 is opt-in only (no forced software renderer); b |
| TOOLDET8 | TOOLDET8 | N | 0 | 1 | 2026-12-17 | TOOL FIX nd_host_test.sh: a HOSTSEL CACHECHECK FAIL line names the uni |
| TOOLFIX | TOOLFIX | Y | 2 | 0 | 2026-12-14 | TOOLFIX: bench.py base charges --row, else PM_ROW, else the worktree r |
| TUTAPP | TUTAPP | N | 2 | 0 | 2026-12-14 | TUTAPP: handoff section (cause status, counter, gate values, next step |
| TUTFADE | TUTFADE | N | 2 | 0 | 2026-12-14 | tool fault, BASESLOT fix: copy run_azahar.sh, az_slot.sh, bench.py fro |
| WAKE60 | WAKE60 | N | 2 | 0 | 2026-12-13 | runs.jsonl: WAKE60 bench runs (cmp 0/12 byte-equal, gate not passed) |
| WIDE1 | WIDE1 | Y | 0 | 1 | 2026-12-17 | WIDE1: runs.jsonl and budget for spot_mac01_det (cmp 0/6 byte-equal, h |
| WIDE2 | WIDE2 | Y | 1 | 1 | 2026-12-17 | WIDE2: runs.jsonl: spot_mac01_det run (cmp DIFF 6 of 6, base 869384132 |
| WIDEFS | WIDEFS | N | 2 | 0 | 2026-12-14 | tool fault, BASESLOT fix: copy run_azahar.sh, az_slot.sh, bench.py fro |
| WINBG1 | WINBG1 | Y | 467 | 0 | 2026-12-13 | WINBG1 done: delete goal page (shroud restored at battle end; room_btl |
| WINDOWS | WINDOWS | Y | 0 | 1 | 2026-12-17 | WINDOWS2: runs and budget records (spot_mac01_det cmp 6/6 equal; mac02 |
| WINDOWS3 | WINDOWS3 | Y | 0 | 1 | 2026-12-17 | WINDOWS2: runs and budget records (spot_mac01_det cmp 6/6 equal; mac02 |
| WINDOWS4 | WINDOWS4 | Y | 0 | 1 | 2026-12-18 | WINDOWS4: run records (flush probe runs; budget 8/8, probe source reve |
| WINREUSE | WINREUSE | Y | 467 | 0 | 2026-12-12 | WINREUSE: bands of rows at the left edge of 2 pinned atlases (the stri |

Note: a merged worktree with tracked dirty count of about 467 has deleted tracked files under build3ds/out (FACT git status), not new work.
