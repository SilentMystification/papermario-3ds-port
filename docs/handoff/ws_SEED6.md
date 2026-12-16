Model: Haiku (type change at 5 lines, one debug line, one host test; the oracle fixed every value).
# SEED6: the Minh T talk picture is clipped out in Widescreen
Worktree build3ds/wt/SEED6, branch SEED6 from SEED2 tip 65a783ab55. PM_ROW=SEED6 PM_LANE=SEED6. Counters C1..C12: none.
## Cause (FACT, code read)
- SEED5 gave `msgspr f144 spr 153 ras 34 ok 1 w 48 h 56` (FACT, wt/SEED2 log #239). The raster is found, the draw drops it.
- Speech bubble clip: msg_draw.c:596 `clipX[0] = pm_wide_left(20)`. With pm_wide 1 it is -20 (pm_wide.h:8). clipX is s32 (common_structs.h:1311).
- The image calls take it as u16 (functions.h:96, draw_img_util.c:15, :73). -20 becomes 65516.
- draw_img_util.c:86 `if (clipX >= (s16)(posX + width)) return false;` is then always true. No strip draws. Same for ITEM_ICON and INLINE_IMAGE.
- The user plays Widescreen (GUESS, handoff_user_reports.md:30). Native (pm_wide 0) gives clipX 20 and draws (the SEED5 run had wide=0, FACT log #14).
- A negative rect x is valid: _SHIFTL masks 12 bits (nd_gbi.h:20), nd_direct_rect sign-extends (nd_direct.c:122-125).
## Edit 1 (one commit): the 4 clip parameters become s32
- Sites: include/functions.h:95-96, src/draw_img_util.c:11-12, :14-15, :71-74, src/msg.c:162-163. Change only `u16 clip*` to `s32 clip*`.
- Before (draw_img_util.c:73-74): `u16 clipX, u16 clipY,` / `u16 clipWidth, u16 clipHeight) {`
- After: `s32 clipX, s32 clipY,` / `s32 clipWidth, s32 clipHeight) {`
- Change no other line. A clip value of 0 or more gives the same result as before (u16 promotes to int in every compare).
## Edit 2 (same commit): the draw result in the msgspr output (SEED2 msg_draw.c:1022)
- Before: `draw_ci_image_with_clipping(sprRasterInfo.raster, ...);` After: `s32 drawn = draw_ci_image_with_clipping(sprRasterInfo.raster, ...);`
- Then call a new helper next to msg_dbg_spr_info (:158): `msg_dbg_spr_draw(drawn, imgDrawPosX, imgDrawPosY, msg_drawState->clipX[0], msg_drawState->clipY[0]);`
- It prints, under pm_debug_has("msgspr"), max 16 lines: `msgspr draw f%u ret %d x %d y %d clip %d %d`.
## Edit 3: host test 3ds/tests/host.d/seed6.sh (pattern: fade2.sh)
- awk-extract draw_image_with_clipping (draw_img_util.c:71 to its closing `}`). Stubs: s16 u16 u8 s8 u32 s32, IMG_PTR const void*, Rect2b,
  `static const NdTRect* dimg_tpl = 0;`, a small NdTRect with the fields the block uses, ND_W0_TR ND_W1_TR ND_TR_H1 ND_TR_H2 as plain
  macros, empty nd_trect_rec, nd_tex_load_tile, nd_tex_load_tile_4b, and nd_rect_tex that stores its 4 coords and the s offset per call.
- Call with 4b, w 48, h 56. Expected (FACT, hand-traced from draw_img_util.c:83 to the end of the function):
  A posX 40 posY 50, clip -20 44 360 60: 2 rects, (160,200,352,328) and (160,328,352,416).
  B posX 40 posY 50, clip 20 44 280 60: the same 2 rects (Native unchanged).
  C posX -30 posY 50, clip -20 44 360 60: first rect x0 -80, s offset 320.
- Print `seed6 ok`. Seeded fault: sed `s32 clipX, s32 clipY` back to `u16` in the extracted copy, build again. A must print FAIL.
## Edit 4: scenario (azt_scenarios.json and bench_defs.json, seed_minht only; this page allows it)
- debug: add ` wide` after `msgspr`. until: `msgspr draw f\\d+` in both files.
## Gate (1 build, 2 Azahar runs)
1. Build. `sh 3ds/tools/nd_host_test.sh` PASS with `seed6 ok`. c0gate.
2. `python 3ds/tools/bench.py run msgbox_talk_det --row SEED6 --why "SEED6: s32 clip, Native talk byte gate"`, then
   `python 3ds/tools/bench.py cmp msgbox_talk_det --row SEED6 --commit $(git merge-base HEAD main)`. Pass: byte-equal.
3. `python 3ds/tools/bench.py run seed_minht --row SEED6 --why "SEED6: wide talk picture draw result"`. Pass: first `msgspr draw` line has `ret 1` and `clip -20`.
## Gate result (oracle read, tip f8f2e5e10d): PASS. No new edit and no new run.
- Read the slot log build3ds/azt/logs/seed_minht.txt, not the run summary. The summary shows only the last line (#271).
- First line #240 `msgspr draw f144 ret 1 x 53 y 0 clip -20 6` (FACT). f144-f156 ret 1. y goes 0, -12, -24, -36, -48 (f147-f151).
- ret 0 from f157 (y -60, -72, -84) is right. Held B passes `[Wait][Scroll 4]` (msg:1080), so the page scrolls up.
  draw_img_util.c `clipY >= posY + height` (6 >= -60 + 56) drops the picture after it leaves the box. Retail does the same.
## Stop and hand back
- A failed step: stop. Hand back the output path. Do not change the design. A missing base is a tool fault (rule 4).
- Pass: SendMessage the oracle, then SubagentHandback: commit hash, host line, cmp result, first 2 `msgspr draw` lines.
