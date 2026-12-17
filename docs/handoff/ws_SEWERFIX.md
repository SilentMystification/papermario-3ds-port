Model: Haiku (one exact edit in pm_gpu.c, one host test, one gate script, 2 Azahar runs).
# SEWERFIX part 2: a native model draw takes TEXEL1 from the walker's last plan, not from its own combine (sewer dim)
## Cause (FACT: part 1 drec, build3ds/wt/SEWERFIX/build3ds/out/sf_diag.txt, and code read)
- Blocks 18, 22, 23 and base 27 (row 28): r 0c0 03340334 becomes 03330333. Stage 0 source 0 changes from texture 1 to texture 0.
  Op 0c2 = 1 (modulate). So the wall draws tex0 x tex0, not tex0 x tex1: the picture dims. Both units stay bound (t 0 and t 1 equal).
- pm_gpu.c:4298 sets `c.t1only = (int)plan_k[3]`. plan_k is the key of the walker's last applied plan (pm_gpu.c:4799, nd_comb.c:236).
  nd_model.c:392 puts it in k.t1only. nd_tmpl.c:436 builds the plan with it. pm_comb.c:43, :57, :72 then rename TEXEL1 to TEXEL0.
- The item combine PM_CC_WINDOW_5 (macros.h:473, set at sprite_shading.c:434) is TEXEL1 only. Its plan sets plan_k[3] = 1.
  The value stays until the next plan change. The record's tile bind uses its own words (nd_tex_set.c:31). The TEV does not.
- The same path runs for every TEXEL1-only walker draw: the item use, the item block hit and the random case. The fix reads the
  record's own words, so no producer can leak through plan_k[3].
## Edit (branch SEWERFIX at ea070c1442, worktree build3ds/wt/SEWERFIX. Do not merge main)
1. pm_gpu.c:4298: delete ` c.t1only = (int)plan_k[3];` from the line. Keep the rest of the line.
2. Add this block after pm_gpu.c:4301 (`if (r13 && r13cb) {...}`). The words are the ones nd_model.c:350 uses:
```c
    { extern int nd_cw_t1only(uint32_t w0, uint32_t w1); /* SEWERFIX: the TEXEL1 rename of this record's own combine, not plan_k[3] */
      const int lcb = c.mode && c.mode->has_cb; /* nd_model.c:350: the list combine wins */
      c.t1only = nd_cw_t1only(lcb ? c.mode->cw0 : c.comb_w0, lcb ? c.mode->cw1 : c.comb_w1); }
```
3. Add 3ds/tests/host.d/sewerfix.sh in the interp9b.sh form. awk on pm_gpu.c gives ok when: no line has `c.t1only = (int)plan_k[3]`,
   one line has `c.t1only = nd_cw_t1only(`, and that line comes after the line with `c.comb_w0 = combw`. Seed: sed puts
   `c.t1only = (int)plan_k[3]; ` back before `memcpy(c.uvx` in a copy. The check of the copy must give fail. Print `sewerfix ok`.
## Not changed (FACT, with reason)
- Row 28 r 104 00000010 to 00000861 (alpha test on, ref 8). The item sets G_AC_THRESHOLD (item_entity.c:957). A render mode op
  writes bits 3-31 only (gbi.h:560-562, nd_st.h:18). So the next XLU model gets the alpha compare, as on the N64.
- Shadow blocks base 34-39 appear byte-equal in the row at 35-40 in another order. The item shadow pair (row 41-42) is new.
## Gate (1 build, 2 runs. Budget: part 1 used 2, total 4 of 8. Counter: none, a fault fix)
1. Commit = build, `sh 3ds/tools/nd_host_test.sh` (sewerfix ok), c0gate.
2. Write build3ds/out/drecmatch.py with the blocks() of drecins.py. Put base blocks in a Counter of the row blocks. missing =
   base blocks with no equal row block. extra = row blocks left. PASS only when: missing is 1, extra is 4, and the missing block
   equals one extra block when both drop their `r 104` line. Print missing, extra and PASS or FAIL.
3. Seeded fault, no run: `drecmatch.py sf_noitem_drec.txt sf_item_drec.txt` (part 1 files) must print FAIL (missing 4).
4. Run 1: sewer_noitem_det with PM_DEBUG_ADD=drec=90 (PM_ROW and PM_LANE = SEWERFIX). Its drec.txt must be byte-equal (cmp) to
   build3ds/out/sf_noitem_drec.txt. That base is the part 1 run at the merge-base game code (git diff 30ad9d6875 ea070c1442 -- src 3ds/src is empty).
5. Run 2: sewer_item_det with PM_DEBUG_ADD=drec=90. `drecmatch.py sf_noitem_drec.txt <its drec.txt>` prints PASS.
## Stop and hand back
- A fail of steps 1-5: stop. Hand back the output path and its last 20 lines. Do not change the edit.
- PASS: commit the runs records, delete this page in the same commit, hand back the commit hash and the 3 gate lines.
