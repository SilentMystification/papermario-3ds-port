Model: Haiku (T1-T3 and T5 are exact edits; T4 is bench.py base pairs, a byte compare only).
# TOOLDET: remove the base noise and the tool faults that stop gates
## Facts (code read)
- The noise box x20..219 y52..347 of the 240x400 shot is screen x 52..347, y 20..219: 296x200, the game viewport (background.c:304 bg_zoom test
  bgMinY 20, bgMaxY 200, bgMaxX 296, plus the wide shift 40). The HUD and the borders are equal. So the 3D picture of the shot frame differs.
- det makes the game side serial: logic inline on the game thread (pm_main.c:599, nd_wq.c:3-4), no frame skip (:762), no interp skip (:793),
  2 audio steps a step (:432), osGetCount counts calls (pm_os.c:59). main.c:101 is the only gRandSeed use of osGetCount, once at boot.
  The shot (pm_gpu.c:3224-3241) waits with SYNCDRAW, then reads the target with the CPU (:2369). No game-side clock read steers a det step (grep of src).
- Inputs that the base does not hold: run_azahar.sh:65 copies the user's live options.ini and :78 the user's live qt-config.ini at every start.
  The user's qt-config.ini changed at 2026-12-14 15:03 (stat). The base stores only scen_hash and tools_hash (bench.py:2120).
  The user config now: graphics_api 2 (Vulkan), async_presentation true, use_disk_shader_cache true, use_vsync true, resolution_factor 1.
- run_azahar.sh:115-116 counts the cap from the Azahar launch. The boot took 25.7 s in lane SEED2, so a cap of 25 s ended the run before the game ran.
- nd_host_test.sh:325 prints PASS when fail is 0. Only the HOSTSEL line (:314) sets fail. A gencache line (gencache.sh:54, `CACHECHECK FAIL`)
  only sets GC_FAIL, which build.sh reads in check mode only (:292, :310). So a CACHECHECK FAIL line can stand above `ND HOST TESTS PASS`.
## Edits (one commit each, branch TOOLDET from main)
- T1 pinned inputs: add 3ds/tools/azahar/qt-config.ini (copy of the user file, then set graphics_api=1, async_presentation=false,
  use_disk_shader_cache=false, use_vsync=false, async_shader_compilation=false) and 3ds/tools/azahar/options.ini (copy of the user file).
  run_azahar.sh :65 and :78 copy these 2 files, not the user files. Keep the sed at :80 and :83. Add both paths to MEASURE_TOOLS in bench.py (read by
  tools_hash :1810), so a base made with other pinned inputs is stale. Values 0 software, 1 OpenGL, 2 Vulkan for graphics_api: GUESS (Azahar enum).
- T2 cap from the game start: run_azahar.sh :116 becomes `while :; do now=$(date +%s); [ "$gs" != 0 ] && [ $((now - gs)) -ge "$T" ] && break`.
  Set `gs=0` at :115. At :119 set `gs=$(date +%s)` together with tl. Keep the 40 s no-log exit at :125 (the boot limit). The .ps1 twin is out of scope.
- T3 host PASS: in nd_host_test.sh, before `cat "$TMPLOG"` (:323), add `grep -q "CACHECHECK FAIL" "$TMPLOG" && { echo "FAIL: a CACHECHECK FAIL line" >> "$TMPLOG"; fail=1; }`.
- T5 shot read through the GPU (BASENOISE2: one fps60 det run gave 12 shots of one hash a47caa656a, same frames and draw counts; the same hash
  failed FADE2, QUIZMO2, INTERP5). Code read: dump_shot reads target VRAM with the CPU (pm_gpu.c:2369) right after C3D_FrameBegin, which
  waits for the GX queue. On the console that read is current. A constant picture over 6 frames is a stale CPU view of VRAM (GUESS: Azahar
  read coherence). Fix: after :2370 add, with `static u8* shot_lin;` above dump_shot:
  `gxCmdQueue_s* q = (gxCmdQueue_s*)&__C3D_Context; if (!shot_lin) shot_lin = (u8*)linearAlloc(240u * 400u * 4u);`
  `if (shot_lin && q->numEntries == 0) { GX_TextureCopy((u32*)src, GX_BUFFER_DIM(7680 / 16, 0), (u32*)shot_lin, GX_BUFFER_DIM(7680 / 16, 0), 240u * 400u * 4u, BIT(3));`
  `gxCmdQueueRun(q); gxCmdQueueWait(q, -1); gxCmdQueueStop(q); gxCmdQueueClear(q); GSPGPU_InvalidateDataCache(shot_lin, 240u * 400u * 4u); src = shot_lin; }`
  (the copy call is the one of bind_main; Wait, Stop, Clear is the citro3d frame-begin order, so the frame records see an empty queue).
- BASENOISE2: merge 995db597a2 (tool print). Merge b42719e20d only with T5, after T4 passes: alone it did not remove the stale run (report).
## Test T4 (decides T1 and T5, budget 8 starts, row TOOLDET)
1. Build once. `bench.py base spot_mac01_det,spot_mac01_fps60_det --commit $(git merge-base HEAD main) --row TOOLDET` 2 times (8 runs).
2. Pass: 4 of 4 lines `two runs equal`. Hand back the 4 lines.
3. On a fail: stop (budget). Hand back the lines and the basesnap_fail paths. The next row tries graphics_api=0 (software).
## Host tests
- host.d/tooldet.sh: run T3's grep on a temp log with a `CACHECHECK FAIL x` line and `fail=0`. Expect fail 1. Seed: a log without the line, expect 0.
- T2: host.d/tooldet.sh also runs the loop condition in a sh function with gs 0 (no break) and gs now-T (break).
## Hand back
- Commit hash, the host line, the T4 lines. Counter: OPEN (no C-counter for tool faults).
