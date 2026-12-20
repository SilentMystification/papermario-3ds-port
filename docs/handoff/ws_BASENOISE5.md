# ws_BASENOISE5: split the frame-60 shot difference into readback, framebuffer content, or Azahar GPU

Worktree: `sh 3ds/tools/wt_new.sh BASENOISE5 main`. Haiku coder. Budget: 6 Azahar starts.
FACT: BASENOISE4 read the shot path (pm_gpu.c shot_decide 2364, SYNCDRAW at 3307/3486, dump_shot 2397, DMA + gxCmdQueueWait 2423-2430). The readback runs after a sync wait. The no-sync candidate is refuted.
FACT: BASENOISE3B: draw records, uploads, spans and clears in frames 56-64 are equal in two runs; the shot hash at frame 60 differs.
OPEN: `shot_lost` (pm_shotchk.h:6-14) flags only a whole 0x5A buffer. A partial DMA passes.
Task, one PMDL switch `shotsplit`, 2 Azahar starts:
1. In dump_shot read the colour buffer twice with a new DMA each time (after the wait), and hash both reads. Log `shotsplit frame N h1 h2`. h1 != h2 in one run: readback race (fix it).
2. Count 0x5A-filled 16-byte rows in the copy before hashing (partial DMA). Log the count.
3. Log the FNV of the colour buffer in 8 horizontal bands, so a diff names its screen region. Compare run A and run B per band.
Report which of the three is true, with the output path. If h1 == h2 in both runs and only the band hash differs between runs, state: framebuffer content differs with equal inputs (emulator GPU or an unread input); then list the bands. Fix a readback race if found; prove with 2 equal `bench.py base dmg_star` runs. Hand back once. Delete this page and ws_BASENOISE3/4 only if a base is stored.
