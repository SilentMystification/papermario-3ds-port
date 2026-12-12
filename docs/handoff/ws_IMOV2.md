# ws_IMOV2: entity models, shadows, animator root and resting models use pm_interp_copy (fps60 L frames)
Row IMOV2. Haiku. Start: the IMOV1 tip (the launch prompt names it). Counter: none of C1..C12. Oracle: INTERP coach (your spawner).
## Cause (FACT, code read, main 57654272d3)
- Entities and shadows: guMtxF2L into entity->transformMatrix or shadow->transformMatrix (src/entity.c:489, :512). draw_entity_model_A..E copy
  it to model->transform (src/entity_model.c:535, :573, :609, :639, :681). appendGfx_entity_model copies it into matrixStack (:355) and loads that copy (:356).
  The loaded address has no leaf (pm_interp.c pm_interp_find): L shows the step value. Shadows of the player, NPCs and items, blocks, chests, virtual entities.
- Other copies into a loaded address: entity_model.c:488, :683, :785, animator.c:763, model.c:2265, :2326 (the 2 frames after a model stops).
- The copies at entity_model.c:535-681 and animator.c:715, :745 go to addresses that no G_MTX loads: do not change them.
## Edit shape (7 sites). pm_interp_copy is in include/pm_interp_fi.h (IMOV1).
Before (src/entity_model.c:355): `gDisplayContext->matrixStack[gMatrixListPos] = model->transform;`
After: `pm_interp_copy(&gDisplayContext->matrixStack[gMatrixListPos], &model->transform);`
- The same at entity_model.c:488, :683, :785 (model->transform) and animator.c:763 (&animator->mtx).
Before (src/model.c:2265): `*model->finalMtx = *curMtx;`  After: `pm_interp_copy(model->finalMtx, curMtx);`  (:2326: `pm_interp_copy(mtg->finalMtx, curMtx);`)
- src/entity_model.c: add `#include "pm_interp_fi.h"` after line 34 (`#include "nd_xf.h"`). animator.c and model.c include it already.
## Order
1. All 7 sites, one commit `IMOV2 0`. 2. Gate. The gate commit deletes this page.
## Gate (1 build, base runs free, 2 Azahar runs)
- `PM_ROW=IMOV2 PM_LANE=IMOV2 sh 3ds/build.sh`. `PM_HOSTSEL=all sh 3ds/tools/nd_host_test.sh` (timeout 600000): `ND HOST TESTS PASS`, `icopy frames 2 bad 0`.
- `python3 3ds/tools/c0gate.py <lane elf>`: calls 0 interp 0 state 0.
- For each of entcape_kmr03_drec (fps60 off: entities and shadows, pm_interp_copy is a plain memcpy) and spot_mac01_fps60_det (K shots):
  `bench.py base <bench> --commit $(git merge-base HEAD main)`, `bench.py run <bench> --row IMOV2 --why "IMOV2 copy sites"`,
  `bench.py cmp <bench> --row IMOV2 --commit $(git merge-base HEAD main)`. Pass: every compare byte-equal.
## Fix rules and stop
Fix compile errors yourself (a missing include). Any other failed check: SubagentHandback `QUESTION <output path>`. The coach resumes you.
Done: SubagentHandback `GATED IMOV2 <tip>`, the c0gate line and both cmp lines. Do not merge.
