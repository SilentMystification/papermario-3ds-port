# ws_IMOV3: entity render functions and effects use pm_interp_copy for matrixStack copies (fps60 L frames)
Row IMOV3. Haiku. Start: the IMOV1 tip (the launch prompt names it). Counter: none of C1..C12. Oracle: INTERP coach (your spawner).
## Cause (FACT, code read, main 57654272d3)
- The walker finds the L matrix by the loaded address (pm_interp_find, 3ds/src/nd_mtx.c:47-51). These sites copy an Mtx into matrixStack and load
  the copy. The copy has no leaf: L shows the step value.
## Sites (12). Directories: src/entity/, src/effects/ only.
- src/entity/HeartBlock.c:53 (data->unk_58), :68 (data->unk_98). src/entity/SuperBlock.c:148 (unk_10), :163 (unk_50), :178 (unk_90).
- src/entity/jan_iwa/Plants1.c:50 (unk_30). src/entity/sbk_omo/Tweester.c:42 (mtxInnerWhirl), :60 (mtxOuterWhirl).
- src/effects/flower_trail.c:183 (part->transformMtx), flower_splash.c:162 (data->transformMtx), footprint.c:131 (part->mtx), star.c:255 (data->trailMatrices[idx]).
## Edit shape. pm_interp_copy is in include/pm_interp_fi.h (IMOV1).
Before (src/entity/HeartBlock.c:53): `gDisplayContext->matrixStack[gMatrixListPos] = data->unk_58;`
After: `pm_interp_copy(&gDisplayContext->matrixStack[gMatrixListPos], &data->unk_58);`
- Add `#include "pm_interp_fi.h"` after the last #include of: HeartBlock.c, SuperBlock.c, Plants1.c, Tweester.c, footprint.c, star.c.
  flower_trail.c and flower_splash.c include it already.
## Order
1. src/entity/ sites, commit `IMOV3 0`. 2. src/effects/ sites, commit `IMOV3 1`. 3. Gate. The gate commit deletes this page.
## Gate (1 build, base runs free, 1 Azahar run)
- `PM_ROW=IMOV3 PM_LANE=IMOV3 sh 3ds/build.sh`. `PM_HOSTSEL=all sh 3ds/tools/nd_host_test.sh` (timeout 600000): `ND HOST TESTS PASS`, `icopy frames 2 bad 0`.
- `python3 3ds/tools/c0gate.py <lane elf>`: calls 0 interp 0 state 0.
- fxparts_drec (fps60 off, pm_interp_copy is a plain memcpy): `bench.py base fxparts_drec --commit $(git merge-base HEAD main)`,
  `bench.py run fxparts_drec --row IMOV3 --why "IMOV3 copy sites"`, `bench.py cmp fxparts_drec --row IMOV3 --commit $(git merge-base HEAD main)`. Pass: byte-equal.
## Fix rules and stop
Fix compile errors yourself (a missing include). Any other failed check: SubagentHandback `QUESTION <output path>`. The coach resumes you.
Done: SubagentHandback `GATED IMOV3 <tip>`, the c0gate line and the cmp line. Do not merge.
