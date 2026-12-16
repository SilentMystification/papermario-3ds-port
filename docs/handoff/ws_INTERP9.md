Model: Haiku (2 line move in main_loop.c, 1 host test, 1 build, 1-2 Azahar runs).
# INTERP9: rectangle anchors with size, marked fills and NdTRect, wraps at the CPU rectangle sites
Worktree build3ds/wt/INTERP9, branch INTERP9 (tip 6038e80b88). PM_ROW=INTERP9 PM_LANE=INTERP9.
## Done on branch (b4197e051f, 0909334aff, 32a83a955f): nd_amap.h, nd_anchor_px, ND_NR_ANCHOR fills, NdTRect pad bit 2, PM_ARECT
   and pm_anchor_begin_s, 26 wraps, host test interp9.sh. msgbox_choice_det 1/1 equal (FACT).
## Result of gate 1: spot_mac01_fps60_det 0/12, about 37.9k px each, 12 distinct md5 (FACT, build3ds/out/cmp_fps60.txt). A fault.
- The game path is the same: audiohash cmds and fnv at f120, f240, f360 (1228, 2837, 4559) equal the base run.log (FACT).
- The base is sound: its odd shots have the md5 of the Native spot_mac01_det shots (f6df30a45d ...) of INTERP7 (FACT).
  The K frames differ too. In mac_01 with a still camera no 2D rectangle moves, so the row must keep every shot byte-equal.
- Cause (FACT code path, GUESS that it fired here): main.c:135-136 runs gfx_task_background, then gfx_draw_frame. The background
  anchors (background_gfx.c:459-481, PM_ARECT) take matrixStack[gMatrixListPos++] with the count the last frame left.
  gfx_draw_frame then sets gMatrixListPos = 0 (main_loop.c:192), and the world writes the same slots again in the same frame.
  A push records only the pointer (nd_at.h:32), and pm_interp_find keys the L matrix by that pointer (nd_mtx.c:91, pm_interp.c:140).
  So a world matrix in an anchor slot gets the anchor's L matrix, and the walker reads the world matrix for the anchor fill.
- Not the cause: 16C8E0 runs only in battle. msg_draw_frame draws no window at f200 (GUESS).
## Edit 3: main_loop.c, one matrix count per frame for the background task and the world
- Before (:177-179): `void gfx_task_background(void) {` / `    gDisplayContext = &D_80164000[gCurrentDisplayContextIndex];`
  After: add `    gMatrixListPos = 0; /* INTERP9: the background anchors and the world share one count; the world never reuses their slots */`
  after the gDisplayContext line.
- Delete `    gMatrixListPos = 0;` at :192 (first line of gfx_draw_frame). gfx_draw_frame has one caller, main.c:136, after gfx_task_background.
- Native (pm_interp_on 0): pm_anchor_begin_s returns at once (hud_element.c:2707), so the background takes no slot. No change.
## Host test: new 3ds/tests/host.d/interp9b.sh (sh and awk on src/main_loop.c)
- Pass when gfx_task_background sets `gMatrixListPos = 0;` before `gfx_draw_background();` and the body of gfx_draw_frame has no
  `gMatrixListPos = 0;`. Print `interp9b ok`. Seeded fault: run the same check on `git show main:src/main_loop.c`: it must fail.
## Gate (1 build, 2 Azahar runs)
1. Build. `sh 3ds/tools/nd_host_test.sh` PASS with `interp9 ok` and `interp9b ok`. c0gate.
2. `bench.py run spot_mac01_fps60_det --row INTERP9 --why "INTERP9 slot fix"`, cmp `--commit $(git merge-base HEAD main)`: 12/12 equal.
3. `bench.py run msgbox_choice_det --row INTERP9 --why "INTERP9 Native"`, cmp: 1/1 equal.
- All 12 shots with one md5: the frozen-shot tool fault. Stop and hand back. Do not run again.
- Moving 2D rectangles (a window that opens, a tattle) change L frames on purpose. They need a new base after the merge, not this gate.
Stop: a failed step: hand back the output path. Pass: SubagentHandback (commit, host lines, 2 cmp results). Delete this page.
