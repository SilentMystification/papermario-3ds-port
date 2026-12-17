Model: Haiku (one debug tool line, one script, one scenario, 1 Azahar run).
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
## Result of row FLICKER3B (FACT: tip b4e78aa211, drec frames 200-250 step 10, flk3_result.txt)
- 3 keys: r 0c0 03340334 in all 6 frames. Key (3fca10a104e52b6f, 079cd6eadd93b53b): 04440ee3 in all 6 frames.
- 04440ee3 is stable and intended: RGB = texture 0 x constant (0c2 func 1, 0c3 ffd9e6e6), alpha = texture 1 (alpha nibbles 4).
  It is a 2-triangle quad, no depth test (r 107 00000f60), alpha blend (r 101 76760000), unit 1 IA4 16x32. Not a brick.
- flk3.py read only the RGB half. Its FAIL is a predicate fault. A source nibble 4 in either half is correct. No leak in this window.
## Next step: find the draws that change between consecutive frames (row FLICKER3C, from b4e78aa211, Haiku)
1. Tool fix: pm_gpu.c:737 `drec_step > 1u` becomes `(drec_step > 1u || drec_count > 1u)`. Readers accept the frame line
   (drec_state.py:41, seedprobe.py:73). Note it in the commit.
2. Write build3ds/out/flk4.py. Key = (t 0 hash, t 1 hash, i hash). For each pair of consecutive frames print each key that
   appears in one frame only, and each key whose r lines (0c0-0fd, 082-096, 101-107) or t hashes differ. Print `flk4 keys <n>`.
3. Self-test, no run: a 3-frame text. One key drops in frame 2: listed. One r 0c3 change in frame 3: listed. No change: `flk4 keys 0`.
4. Add scenario flk_tik_btl_det1 and its bench in one commit: the flk_tik_btl_det line with `drec=240:40:1`, until
   `drec frame 279 seq`, cap 25. Run it once (PM_ROW=FLICKER3C). Run flk4.py on its drec.txt.
## Stop and hand back
- A tool fault or a failed self-test: stop. Hand back the output path and its last 20 lines.
- Else commit the tool fix, scenario, bench, runs and flk4.py output (build3ds/out). Hand back the hash and the flk4 list
  (key, frames, changed lines). The oracle reads the list. Do not diagnose it. Do not delete this page.
