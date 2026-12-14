# HANDOFF (overwritten each handoff)

## Main
main = 84e610082e. Merged this session: AZQ, AZOOM, AZVK (flatpak XDG fix), BASESLOT, MEMCUT2 (log ring 128 KB, memcheck now fits), TOOLFIX (base charges --row), DISKGC tools.
No new build since these merges. A new build needs: `sh 3ds/build.sh` as a background job, then binchk. No console push until the user says the console is ready.

## Open branches (each in build3ds/wt/<id>; run with PM_ROW=<id> PM_LANE=<id>)
- RUINSBG (4ce8dde1dc): Dry Dry Ruins background fix; marker `rbgsky f<frame>` is in. Left:
  `python3 3ds/tools/bench.py run isk01_cgfx_drec --row RUINSBG --why "RUINSBG marker"`, then
  `python3 3ds/tools/bench.py cmp isk01_cgfx_drec --row RUINSBG --commit 3d6f2ecea4 --expect rbgsky`; host: `PM_HOSTSEL=all sh 3ds/tools/nd_host_test.sh`. Worktree has uncommitted runs.jsonl/test_budget.csv (do not commit by hand). Open: window glass render mode.
- TUTFADE (3a9fae3a8d): battle wipe stale frame (pm_gpu_want_prev in screen_overlays.c). Left: base/run/cmp of battle_start_f182_cold --expect <marker>; a marker word is not yet added. memcheck was OVER before MEMCUT2 (recheck). Second bench: btrans_stand_enc.
- WIDEFS (8bae616697): Widescreen option only: intro, title, demo, file select 4:3 with 40 px Native bars (game_modes.c pm_aspect_for_mode). Left: add marker `pm_log_d("title: 4:3 bars mode %d")`, run+cmp intro_native_w600 and title_det with --expect. The 0 1 reading is a one-line alternative.
- FIREFX/FIREFX2 (97f2dd6f24, page ws_FIREFX.md): kkj_27 candles and kkj_14 fireplace likely a missing TEXEL1/aux tile bind for custom gfx (nd_model.c:337/:346 refusal to walker). Ruins flame separate (flame.c, nd_flame.c). Next: log texture-unit state for those combine words.
- TUTAPP (c6e655d77c, ws_TUTAPP.md): Tutankoopa appear; candidate cause = per-draw reset of swirl keyframe idx. Run tutapp_appear to confirm.
- AZREUSE (21acc9faa7): warm Azahar reuse (az_warm.sh); unproven ("cannot open display :93").
- BTLDET: bench_defs.json edit uncommitted in build3ds/wt/BTLDET; coder commit was refused by the classifier. User decision pending.
- BTLCEN: census failed; rerun as a new row id.
- Delete: DISKGC (cherry-picked), SBK1old, WAKE60. lane-c parked.

## Other open
No battle byte gate (xfer_bexit_det). cmd_run retry slot path. Root-owned coredump 908 MB. verify_list.md section f. MRGBEH nd_rng_geom_ok lines.
Every drec diff needs a marker word (bench.py:2623).
