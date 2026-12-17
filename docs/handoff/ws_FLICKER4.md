Model: Haiku (two scenarios, one filter step, 2 Azahar runs, no game code edit).
# FLICKER4: capture the tik_01 field block entities. Branch FLICKER4 from FLICKER3C tip da1e46c43f.
## Decision on FLICKER3C (FACT: FLICKER3C_flk4.txt and the code)
- Change (1) is the 2-triangle XLU quad without depth test (r 107 00000f60). r 0c3 ramps by 3 per frame and turns at ffd0e0e0:
  a pulse with a 30-frame half period. It is not a brick.
- Change (2) is one 6-index quad. It has one texture (r 0c0 03330333). Its raster hash and size (32x64 or 64x64) change per
  frame: an animated sprite. It is not a brick.
- No 2-texture key changes in frames 240-279. The battle stage walls are SURFACE_OPA_NO_ZB (rm 0x4, ROM tree of tik_bt01).
  The battle capture has no brick flicker. Its subject was a GUESS of FLICKER3.
- New subject (GUESS, the user confirms): the "1x1 and 2x2 bricks" are the block entities. tik_01 makes an Entity_Hammer2Block
  (aabb 50, Block.c:654-665) at (-240, -10, 0) (tik_01/entity.c:65). Its list (gfxin Hammer2Block.c) loads one CI4 16x32
  texture, S mirror wrap mask 4, T clamp mask 5, bilinear. entity_model.c:451 sets its combine (em_tail, :36-49).
  It draws through nd_rec_ent_draw (nd_rec.c:502), not through the model record path that STATELEAK and SEWERFIX touch.
## Steps
1. Copy build3ds/wt/FLICKER3C/build3ds/out/flk4.py to 3ds/tools/flk4.py. Commit it.
2. Add scenario and bench flk_tik01_blk_det in one commit: debug `warp=tik_01:4 pos=-150:-10:40 det loglevel=debug drec=240:40:1`,
   until `drec frame 279 seq`, cap 25. Add flk_tik01_blk_mv_det the same, plus `padscript=wait200,left*20,right*20,left*20,right*20`.
3. Run flk_tik01_blk_det once (PM_ROW=FLICKER4 PM_LANE=FLICKER4). Run flk4.py on its drec.txt into build3ds/out/FLICKER4_still.txt.
4. Find the block draw: a `draw` block with `t 0` dim 00100020 and no `t 1`. Write its t 0 hash and n to build3ds/out/FLICKER4_key.txt.
   More than one such draw, or none: write all of them (or `none`). Do not choose.
5. Grep FLICKER4_still.txt for each t 0 hash of step 4. Write the lines to build3ds/out/FLICKER4_block.txt.
6. If step 5 is empty, run flk_tik01_blk_mv_det once and repeat steps 3-5 into FLICKER4_mv.txt and FLICKER4_block_mv.txt.
## Stop and hand back
- A tool fault (no drec.txt, no frame lines, a run that hangs): stop. Hand back the output path and its last 20 lines.
- Else commit the scenarios, benches, runs and flk4.py. Hand back the hash, FLICKER4_key.txt, and the first 20 lines of each
  FLICKER4_block*.txt. Do not diagnose. Do not delete this page. The oracle writes the fix page from these lines:
  - block key absent in some frames: the draw is skipped (entity record or cull path).
  - block key with a changed r or t line: a state leak (the changed register names the field).
  - no line in both runs: the block state is stable. The flicker is geometric (depth or seams). The oracle then writes a depth page.
