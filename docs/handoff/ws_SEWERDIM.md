Model: Haiku (a diagnosis run pair with a byte compare, then a decision table. No game code edit in this row).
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
- Cause: OPEN. The item path above is the first candidate (GUESS). The steps below decide it with a byte compare only.
## Steps (branch SEWERDIM from main, budget 8 starts, row SEWERDIM)
1. Add 2 scenarios and benches in one commit (azt_scenarios.json, bench_defs.json, copy the spot_mac01_det form, cap 45, no picture gate):
   - sewer_noitem_det: `warp=tik_01:0 shots shotwin=60:300:10 loglevel=debug det psochk`, until `shot \d+ frame 350`.
   - sewer_item_det: the same line plus `testitem=m`.
2. Build once. Run `python 3ds/tools/bench.py run sewer_noitem_det,sewer_item_det --row SEWERDIM --why "SEWERDIM: item draw dims the sewer"`.
3. Compare the 2 shot sets shot by shot with a script (count the differing pixels and the bbox per shot, in build3ds/out/sewerdim_cmp.txt).
   Also copy the `warp: scene frame0` line and every `psochk bad` line of both runs to the same file.
## Decision (write the result line by line in the hand-back, no picture reading)
- A: the shots before the item frame are equal, and after it the diff box is only the item (bbox under 40x40 px): the item draw does not dim.
  Hand back. The oracle then writes the next trigger (an item block hit) from the code.
- B: after the item frame the diff covers the viewport (bbox wider than 200 px): the item draw dims the picture. Hand back the first shot
  that differs and the psochk lines. The oracle names the leaking state from them and writes the fix page.
- C: the shots before the item frame differ: base noise (ws_TOOLDET.md). Stop and hand back. Do not run again.
## Hand back
- Commit hash, the 2 run results, build3ds/out/sewerdim_cmp.txt (the first 20 lines), and A, B or C.
