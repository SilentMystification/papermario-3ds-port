Model: Haiku (no game code edit: the fix is the SEWERFIX edit. One gate script, one scenario, 1 Azahar run).
# FLICKER3: tik_01 brick flicker (1x1 and 2x2 bricks). Branch from main (SEWERFIX is merged: adeed674b7).
## The panner is not the cause (FACT, code and ROM read)
- The panner runs on misu only (tik_01.inc.c EVS_PreBattle). misu is the water (tik_t_taki7tif, render mode 0x11), not a brick.
- dv -500 per frame gives panMainV -500 >> 8 steps of 1.95 units (model.c:1440-1441). The 12-bit field wraps once per
  4096 / 1.95 = 2097 frames. Both start forms (nd_tex_set.c:115, nd_tex.c:174-181) give the same row mod the tile period
  when the tile wraps (taki7 header wrapH 0 = wrap, mask <= 10). So no per-frame jump. At 60 fps the K frame replays the
  same record panner words (rw[18..21], model.c:1488-1491): no lerp and no jump.
## The cause (FACT chain, the last link GUESS)
- The bricks are 2-texture models. tik_tn_kabe3tif (kabe, kabe2, exit) and tik_t_kazari1tif (futi, waku2) have an
  independent aux texture (ROM header extraTiles 3). So their combine reads TEXEL0 and TEXEL1.
- Before SEWERFIX, pm_gpu.c:4298 took t1only from the walker's last plan (plan_k[3]), not from the record's own combine. SEWERFIX part 1 drec
  (FACT): this turns TEV stage 0 source texture 1 into texture 0 (r 0c0 03340334 to 03330333) on every 2-texture world draw.
- GUESS: in a battle the last walker plan before a stage draw changes from frame to frame (sprites, HUD). Then each frame draws
  the bricks as main x aux or as main x main. That gives two brick patterns in turn.
- The SEWERFIX edit on main (pm_gpu.c:4302-4304, nd_cw_t1only of the record's own words) removes it at both rates. Its host test
  sewerfix.sh (with seed) covers the edit. No new code edit here.
## Gate (0 builds besides the first, 1 run)
1. Write build3ds/out/flk3.py: it reads drec.txt with `frame <F>` lines (drec step > 1, pm_gpu.c:737). For each draw with
   two `t` lines of different hashes, key = (t 0 hash, t 1 hash). PASS when each key has one identical r 0c0 line in every frame
   and that line has a source nibble 4 (texture 1). FAIL prints the key and the differing lines. No 2-texture draw: FAIL (tool).
2. Self-test, no run: write a 2-frame drec text with one key. Same r 0c0 03340334 in both: PASS. 03330333 in frame 2: FAIL.
3. Add scenario and bench flk_tik_btl_det in one commit: debug `warp=tik_01:0 battle=BTL_TIK2_FORMATION_01:BTL_TIK2_STAGE_00
   battlef=30 det loglevel=debug drec=200:6:10`, until `drec frame 250 seq`, cap 25 (BTL_TIK2_STAGE_00 = tik_01: tik2/area.c:29, :35).
4. Run it once with PM_ROW=FLICKER3 PM_LANE=FLICKER3. Run flk3.py on its drec.txt. It must print PASS.
## Stop and hand back
- A fail of steps 1-4: stop. Hand back the output path and its last 20 lines. A FAIL in step 4 means a second leak path.
- PASS: commit the scenario, bench and run records, delete this page in that commit. Hand back the hash, the self-test lines and
  the flk3.py line. Then the orchestrator puts a user check on verify_list.md (tik_01 battle bricks steady, 30 and 60 fps).
