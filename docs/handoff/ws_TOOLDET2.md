Model: Haiku (one function body in pm_gpu.c, one header, one host test; the oracle fixed every call).
# TOOLDET2: the shot reads a DMA copy of the colour buffer, and a lost copy is logged
Worktree build3ds/wt/TOOLDET2 from main (61fc1b97e4 or later), branch TOOLDET2. PM_ROW=TOOLDET2 PM_LANE=TOOLDET2. Counters C1..C12: none.
## Facts (code read and the TOOLDET2 runs)
- fps60 takes 2 shots per game frame: shot_decide and dump_shot run at the L begin (pm_gpu.c:3239, :3256) and at the K begin
  (pm_gpu_key_show :3415, :3422). shotwin=200:6 gave 12 shots, 2 per frame 200..205, in both runs (FACT, a.log and b.log #60-#72).
- Run b: 12 different hashes, and the 2 shots of one frame differ (FACT). Run a: 12 equal hashes 03276340e3 (FACT).
  So in run a no read saw any new picture for 6 frames, at L and at K. A skipped or repeated game frame cannot give that (the frame
  and draw counters advance, FACT). The fault is in the read, not in which frame is read. det (30 FPS) reads only at the L begin.
- dump_shot (pm_gpu.c:2370-2381): a GX_TextureCopy to shot_lin, then `src = shot_lin` with no proof that the copy reached
  the CPU view. shot_lin comes from pm_linear_alloc at the first shot frame (:2375), so it reuses freed linear memory.
- The coder GUESS (numEntries != 0, direct read) is unlikely: C3D_FrameBegin clears the queue, and nothing queues before dump_shot (:3245-3256).
- GUESS (emulator source not in the repo): Azahar keeps the result of an accelerated TextureCopy in a host surface. The CPU sees it only
  through a page-trap flush. The pre-T5 direct VRAM read depended on the same flush and was also stale. A GSP DMA (GX_RequestDma)
  flushes its source and writes plain guest memory. On the console a DMA from VRAM to linear memory is a raw copy, as the TextureCopy now.
## Edit 1: 3ds/include/pm_shotchk.h (new, pure)
- `static inline int shot_lost(const unsigned char* p, unsigned n, unsigned char pat)`: 1 when all n bytes equal pat, else 0.
  Seeded fault: under `-DSHOTCHK_FAULT` it tests only p[0].
## Edit 2: pm_gpu.c dump_shot (:2371-2381) and pm_gpu_init (after :2075)
- pm_gpu_init: `if (pm_debug_has("shots")) shot_lin = (unsigned char*)pm_linear_alloc(240u * 400u * 4u);` (no recycled texture memory).
- Before (:2377): `GX_TextureCopy((u32*)src, GX_BUFFER_DIM(7680 / 16, 0), (u32*)shot_lin, GX_BUFFER_DIM(7680 / 16, 0), 240u * 400u * 4u, BIT(3));`
- After, in the same block, in this order:
  `memset(shot_lin, 0x5A, 240u * 400u * 4u); GSPGPU_FlushDataCache(shot_lin, 240u * 400u * 4u);`
  `GX_RequestDma((u32*)src, (u32*)shot_lin, 240u * 400u * 4u);` then the existing Run, Wait, Stop, Clear and InvalidateDataCache lines.
  `int lost = shot_lost(shot_lin, 240u * 400u * 4u, 0x5A);` If lost, do the DMA block once more and test again.
  Store `unsigned qn = q->numEntries;` before the add. Then `pm_log_evt("shot read dma q %u retry %d lost %d", qn, retry, lost);`.
  Keep `src = shot_lin`. When the queue is not empty, wait for it (gxCmdQueueWait(q, -1)) before the add, and do not read VRAM direct.
- Remove the old TextureCopy line. Change nothing else in dump_shot. The shot bytes of a fresh read do not change (raw copy both ways).
## Edit 3: host test 3ds/tests/host.d/shotchk.sh (pattern: fade2.sh)
- Compile pm_shotchk.h with gcc. Cases: 64 bytes all 0x5A gives 1. The same with byte 37 = 0x00 gives 0. 64 bytes all 0x00 gives 0.
- Build again with -DSHOTCHK_FAULT. Case 2 must give the wrong answer, and the script prints `shotchk ok` only when it does.
- grep check: dump_shot holds `GX_RequestDma` and no `GX_TextureCopy`.
## Gate (1 build, 2 Azahar runs)
1. Build. `sh 3ds/tools/nd_host_test.sh` PASS with `shotchk ok`. c0gate.
2. `python 3ds/tools/bench.py base spot_mac01_fps60_det` (one call, 2 runs). Pass: the 2 runs are byte-equal and the base is stored.
   Also every `shot read dma` output line has `lost 0`. Report the retry count.
## Stop and hand back
- Two runs differ with `lost 0`: stop. Hand back the basesnap_fail path and both logs. The oracle decides the next step.
- Any `lost 1`: stop. Hand back the output (the DMA did not land; tool fault, rule 4).
- Pass: SubagentHandback: commit hash, host line, base result, 2 `shot read dma` lines. Delete this page in the last commit.
