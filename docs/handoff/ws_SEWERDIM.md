Model: Haiku (scenario edit and one run pair on branch SEWERDIM tip 06270a4d0f; no game code edit). Starts after TOOLDET T5 is on main.
# SEWERDIM: the sewer picture dims at an item use, at an item block hit and at random while Mario moves (area_tik)
## Facts (code read)
- No dim writer is in src/world/area_tik: 0 files for the 12 writer names of ws_DIMBG.md (FACT, grep). The tik maps have no bgName
  (world.c:345 `{ MAP(tik_01), .songVariation = 1, .sfxReverb = 2 }`), so there is no sky layer. What dims is the 3D picture.
- 22 tik files call SetSpriteShading (tik_01 main.c:20 SHADING_TIK_01). With gSpriteShadingProfile->flags != 0 the item draw takes another path:
  the world item (appendGfx_item_entity) uses Gfx_RM2_ALPHATEST at item_entity.c:950 and PM_CC_2F/PM_CC_32 at :975. The popup icon uses the
  same at :1148 and :1169, with 3 tiles at :1173-1185.
  Maps without shading take Gfx_RM1_ALPHATEST. So the item draw is different only in shaded maps such as the sewers.
- An earlier leak of the same draw class is fixed at item_entity.c:955 and :1145 (LEAK: a cycle that the next draw inherited).
- The debug switch testitem=m makes a real item entity beside Mario at scene frame 30 (pm_warp.c:2050-2052).
- Cause: OPEN. The item path above is the first candidate (GUESS).
## Result of pair 1 (b1ee748aee, 06270a4d0f): void
- Every shot of both runs differs in the box x20-219 y52-347 by 54902-58928 px: the viewport box and size of the base noise (ws_TOOLDET.md T5,
  stale CPU read of the target). Shot 0 was frame 60, after the item frame, so no shot came before the item.
- psochk `bad 832` of 832 is a tool fault, not a picture fault (FACT): nd_ntab_rec_e (nd_walk.c:397) calls nd_psochk_draw before
  nd_ntab_rec runs the record, so the walker side (nd_walker_desc, nd_comb.c:138-145: the last applied snap) is the state of the draw
  before. The same count with and without the item confirms it. Do not use psochk for this row.
## Steps (branch SEWERDIM, budget: the starts left in its row)
1. Merge main (with TOOLDET T5) into SEWERDIM. In both scenarios: delete `psochk`, set `shotwin=20:300:10`, until `shot \d+ frame 310`.
2. Build once. Run `python 3ds/tools/bench.py run sewer_noitem_det,sewer_item_det --row SEWERDIM --why "SEWERDIM pair 2: shots before and after the item"`.
3. Write build3ds/out/sewerdim_cmp.txt: per shot index the frame, the differing pixel count and the bbox. Add the `warp: scene frame0` line
   of both runs (the item frame is frame0 + 30).
## Decision (write the result line by line in the hand-back, no picture reading)
- C: a shot before the item frame differs: the base noise is still there. Stop and hand back. Do not run again.
- A: shots before the item frame are equal, and every later diff bbox is under 40x40 px: the item draw does not dim. Hand back.
- B: a later diff bbox is wider than 200 px: the item draw dims the picture. Hand back the first such shot and its frame.
## Hand back
- Commit hash, the 2 run results, the first 20 lines of build3ds/out/sewerdim_cmp.txt, and A, B or C.
