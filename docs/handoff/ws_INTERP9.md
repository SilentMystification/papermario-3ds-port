Model: Haiku (one helper, 3 runner hooks, one-line wraps at listed sites; core 0 cost is one branch per rectangle).
# INTERP9: rectangle anchors with size, marked fills and NdTRect, wraps at the CPU rectangle sites
Worktree build3ds/wt/INTERP9 from main, branch INTERP9. PM_ROW=INTERP9 PM_LANE=INTERP9. Counters C1..C12: none.
## Facts (code read, main 9a69f8370e)
- An anchor (hud_element.c:2691-2711) pushes a translate leaf and sets nd_anchor_mark. Only NDC_TEXRECT records carry the mark (nd_rec.c:543).
  nd_texrect_run shifts them by the L minus K translate (nd_tex_set.c:194-202, nd_mtx.c:22-33). Fills (nd_tx.h:51-53, run nd_rect.c:316) and
  NdTRect (nd_direct.c:332-333, run :303-328) ignore the mark. A rectangle whose size changes keeps its key size at t = 0.5.
- render_complex_hud_element writes its matrix with guMtxF2L (hud_element.c:1834) inside FI_OPEN (:2062, :2126): a leaf. No edit there.
## Edit 1: mechanism
- include/pm_interp_fi.h: `extern void pm_anchor_begin_s(const void* key, unsigned idx, int x, int y, int w, int h);` and
  `#define PM_ARECT(key, idx, x, y, w, h, stmt) do { pm_anchor_begin_s((const void*)(key), (unsigned)(idx), (x), (y), (w), (h)); stmt; pm_anchor_end(); } while (0)`
- hud_element.c after :2702: pm_anchor_begin_s is pm_anchor_begin, but the leaf is `guScaleF(mf, w > 0 ? w : 1, h > 0 ? h : 1, 1); mf[3][0] = x; mf[3][1] = y;`
  then `guMtxF2L(mf, &gDisplayContext->matrixStack[gMatrixListPos]);` and the same push and mark.
- New pure 3ds/include/nd_amap.h: `static inline int nd_amap(float tL, float tK, float sL, float sK, int v)`:
  `const float r = (sL == sK || (sK > -1e-6f && sK < 1e-6f)) ? 1.f : sL / sK; return (int)floorf(tL + ((float)v - tK) * r + 0.5f);`
  (v, tL, tK in the same unit; one division only when the size changed.)
- nd_mtx.c: `void nd_anchor_px(int q, int* x0, int* y0, int* x1, int* y1)` maps 2 corners with nd_amap from nd_mv / nd_mv_k top
  ([3][0], [3][1] translate, [0][0], [1][1] size). q = 4: quarter pixels (translate x 4). Declare it in nd.h next to :35.
- nd_nr.h after :20: `#define ND_NR_ANCHOR 0x40000000u`. nd_tx.h :51-53: add `| (nd_anchor_mark ? ND_NR_ANCHOR : 0u)` to the second word of
  nd_rect_fill and nd_rect_sfill. Declare `extern int nd_anchor_mark;` in nd_tx.h. FILL_SX10 (nd_rect.c:318) never reads bit 30.
- nd_rect.c after :322: `if ((w1 & ND_NR_ANCHOR) && pm_interp_repl) { lrx++; lry++; nd_anchor_px(1, &ulx, &uly, &lrx, &lry); lrx--; lry--; }`
- nd_tex_set.c :197: keep the shift when the size is equal (dx path). Else decode the 4 signed 12-bit fields and use nd_anchor_px(4, ...).
- nd_direct.c :332: `NdTRect c_ = *r; if (nd_anchor_mark) c_.pad |= 2u;` and record &c_. :320: when `(r->pad & 2u) && pm_interp_repl`,
  map w0 and w1 as in nd_tex_set.c before nd_direct_rect.
## Edit 2: wraps (pixel x, y, w, h of the drawn rectangle; quarter values >> 2)
- msg_draw.c msg_draw_frame: :2176 `PM_ARECT(msg_draw_frame, style << 8 | 16, posX + 8, posY + 8, sizeX - 16, sizeY - 16, nd_rect_sfill(...));`
  :2194 idx 17 (+3, size - 6), :2196 idx 18 (+5, size - 10), :2355 idx i with quads[i] (ulx >> 2, uly >> 2, (lrx - ulx) >> 2, (lry - uly) >> 2).
- draw_box.c :702, :705, :708, :711 (idx 0-3, the piece rectangle) and :750 (idx 4). Key `drawContentsArg0`.
- battle/16C8E0.c :807-808 and :816-817 key &gTattleBgTextureYOffset, idx 2 * i + k. :842 and :848 key cam, idx 64 and 65, the viewport rectangle.
- filemenu_common.c:199 and pause_main.c:860: key the function, idx `(u32)uls << 16 ^ (u32)ult ^ (u32)tileIdx << 28`.
- draw_img_util.c :169-170 and :180: key raster, idx `texRect.ulx << 16 | texRect.uly`, the drawRect.
- background_gfx.c :458-480 key &gGameStatusPtr->backgroundMinX, idx 0-4. screen_render_util.c :235 and :237 key camera, idx 0 and 1.
- No wrap: msg_draw.c:806-814 (fixed sign rectangles, windowSize.y = 72 at :764), off-screen targets (draw_box.c:770, screen_render_util.c:196, :206).
## Host test 3ds/tests/host.d/interp9.sh: gcc on nd_amap.h. Translate (tL 12, tK 10, sL = sK 20, v 10) gives 12. Size (sL 24, sK 20): v 10 gives 12, v 30 gives 36. sK 0 gives a shift.
- A fill word with ND_NR_ANCHOR decodes to the same 4 values through FILL_SX10. `-DAMAP_FAULT` uses tK for tL: the script needs FAIL. Print `interp9 ok`.
## Gate (1 build, 2 Azahar runs)
1. Build. `sh 3ds/tools/nd_host_test.sh` PASS with `interp9 ok`. c0gate.
2. `bench.py run msgbox_choice_det --row INTERP9 --why "INTERP9 Native frame"`, cmp `--commit $(git merge-base HEAD main)`: all equal.
3. `bench.py run spot_mac01_fps60_det --row INTERP9 --why "INTERP9 key frames"`, cmp: one parity (GUESS even) all equal. Report both.
Stop: a failed step: hand back the output path. Pass: SubagentHandback (commit, host line, 2 cmp results). Delete this page.
