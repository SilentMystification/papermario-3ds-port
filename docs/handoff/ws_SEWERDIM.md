Model: Haiku (runs and a compare table, no game code edit). Starts after TOOLDET4 is merged on main (a det base pair is then sure).
# SEWERDIM: the sewer picture dims at an item use, at an item block hit and at random while Mario moves (area_tik)
## Facts (code read and pair 2 logs)
- No dim writer is in src/world/area_tik (FACT, grep). tik maps have no bgName (world.c:345). What dims is the 3D picture.
- Shaded maps draw the item with func_801491E4 (sprite_shading.c:429-437: cycle 1, prim 0,0,0,0,alpha, PM_CC_WINDOW_5 or PM_CC_02).
  Item tiles 1 and 2 are set at item_entity.c:983-989 and :1009-1015. testitem=m spawns the item at scene f30 (pm_warp.c:2050-2052).
- Pair 2 (build3ds/wt/SEWERDIM/build3ds/out/sewerdim_cmp.txt, FACT): shots f20-f80 equal. f90-f290 differ by 37034-37060 px in
  the full viewport box x20-219 y52-347. f300 and f310 differ by 1441 and 1451 px in x20-24 only.
- The logs agree except for the item (FACT, diff of the 2 logs): f81 rom reads 2 vs 0, dlc2 static tri 82708 vs 81684
  (+4 tri per frame, GUESS the item and its shadow), texture slots +1 (ens_slot 46 vs 45, glyph slot 48 vs 47).
- ndmdiff and ensstale lines come in both runs. They do not separate the runs.
- TOOLDET4 facts (coordinator): a det pair of one bench can be equal on shot 0 and differ on all later shots (cmds 1240 vs 1239 at f120).
  The pair 2 shape (equal, then a full viewport diff) is the same shape. So pair 2 does not prove that the item dims (GUESS: base noise).
- Cause: OPEN. No state that the item draw leaves and the next world draw reads was found by code read:
  rgb_scale is set per epoch (nd_geom.c:267, :412, nd_shape.c:442) and per model range (nd_model_set.c:40).
## Steps (branch SEWERDIM from main after TOOLDET4, a new row budget: 3 Azahar starts, 0 builds besides the first)
1. Build once.
2. Run `python 3ds/tools/bench.py base sewer_noitem_det --row SEWERDIM --why "SEWERDIM control: no item pair"`.
   If the 2 runs differ: stop. That is a tool fault (rule 4). Hand back the output path.
3. Run sewer_item_det once: `python 3ds/tools/bench.py run sewer_item_det --row SEWERDIM --why "SEWERDIM item vs base"`.
   bench.py cmp has no option to compare 2 benches (FACT, bench.py:3359). Compare its shots with the stored sewer_noitem_det base
   shots with the pair 2 compare script. Write the table to build3ds/out/sewerdim_cmp3.txt (shot, frame, px, bbox).
## Decision (no picture reading)
- A: f90-f290 equal: the item does not dim in Azahar. Pair 2 was base noise. Hand back. The orchestrator asks for a console capture.
- B: f90-f290 differ again with the full viewport box: the item changes the world draw. Hand back the first differing shot.
  The oracle then writes the fix page from a per draw state compare at that frame.
## Hand back
- Commit hash, the base result, the cmp3 table (first 20 lines) and A or B.
