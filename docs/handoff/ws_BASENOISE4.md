# ws_BASENOISE4: dmg_star base differs at frame 60 though every GPU input is equal

Worktree: `sh 3ds/tools/wt_new.sh BASENOISE4 main`. Haiku coder. Budget: 6 Azahar starts.
FACT (BASENOISE3B, a87abf83d5, dump tools stay): in frames 56-64 two runs have equal draw records, texture uploads, span hashes and clears.
The shot hash at frame 60 still differs (13 of 15 shots differ).
Candidate: the shot readback reads the render target before the GPU finishes the frame (no sync), so the PPM depends on GPU timing.
Task: read the shot read path (pm_gpu.c shot writer, frame-end wait, rd_sync / C3D_FrameSplit) to a file, line and value.
Fix the missing sync if it exists. Prove with 2 equal `bench.py base dmg_star` runs. Add a host test only if a path allows one.
Keep ws_BASENOISE3.md facts; delete both pages when `bench.py base dmg_star` stores a base. Hand back once.
