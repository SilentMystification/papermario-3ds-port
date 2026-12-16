/* nd_rect.c: the handlers of G_TEXRECT and G_FILLRECT (CORE-3, plan_s10_path S10 handler modules). The walker (the former pm_gbi.c) dispatches the words
 * here. The rectangle state is nd_c0; the walker helpers they use are in the former pm_gbi.c and declared in nd_int.h. Output: pm_gpu_tex_rect and pm_gpu_fill_rect. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "ultra64.h"
#include "gbi_custom.h"
#include "pm_gpu.h"
#include "nd.h"
#include "pm_tex.h"
#include "pm_port.h"
#include "nd_int.h"
#include "nd_snap.h" /* NDR0E2 */
#include "nd_nr.h" /* INTERP9: ND_NR_ANCHOR */
extern int pm_interp_repl;

/* GLOB: definitions moved here from the former pm_gbi.c (layout only). */
int fold_axis(int plo, float width, float a0, float a1, float mw, int flip, int negclamp, FoldSeg* out) {
    float b[8];
    int nb = 0, n = 0, i;
    if (!(a1 > a0) || width < 1.f) return 0;
    b[nb++] = a0;
    for (i = -2; i <= 2; i++) if (i * mw > a0 && i * mw < a1) b[nb++] = i * mw;
    b[nb++] = a1;
    for (i = 0; i + 1 < nb; i++) {
        float x = b[i], y = b[i + 1], mid = (x + y) * 0.5f;
        FoldSeg* g = &out[n];
        g->p0 = plo + (int)((x - a0) / (a1 - a0) * width + 0.5f);
        g->p1 = plo + (int)((y - a0) / (a1 - a0) * width + 0.5f);
        if (g->p1 <= g->p0) continue;
        if (mid < -2.f * mw || mid >= 2.f * mw || (negclamp && mid < 0.f)) g->u0 = g->u1 = 0.f;
        else {
            int k = (int)floorf(mid / mw);
            if (k & 1) { g->u0 = ((k + 1) * mw - x) / mw; g->u1 = ((k + 1) * mw - y) / mw; }
            else { g->u0 = (x - k * mw) / mw; g->u1 = (y - k * mw) / mw; }
        }
        if (flip && !(mid < -2.f * mw || mid >= 2.f * mw || (negclamp && mid < 0.f))) { g->u0 = 1.f - g->u0; g->u1 = 1.f - g->u1; }
        n++;
    }
    return n;
}

/* MERLON: the texel shift that brings a WRAP tile coordinate (no mirror, no clamp, mask m) into the period that starts at the tile origin SL (10.2),
 * as the RDP mask does: whole periods of 1 << m texels. 0 when the tile clamps, mirrors or has no mask, or when the span crosses a period edge. */
static float wrap_period_shift(float st, unsigned sl, unsigned cm, unsigned mask, float span) {
    if ((cm & 3u) || !mask || mask > 10u) return 0.f;
    const float per = (float)(1 << mask), rel = st - (float)sl * 0.25f;
    const float k = floorf(rel / per);
    const float r0 = rel - k * per;
    if (span < 0.f) span = -span;
    if (r0 + span > per) return 0.f;
    return k * per;
}

/* CORE-3 census: calls of each handler (the census counts ops by handler module: nd_rect here, the former pm_gbi.c for the rest) */
/* nd_rect_tex_n, nd_rect_fill_n: defined in nd_core.c (host-linked census counters, ST host fix) */



/* A texture rectangle into an off-screen color image, sampled from a TLUT held in TMEM. The
 * shaded-sprite code draws its 16-entry shadow/highlight palette this way. Returns 1 if done. */
static __attribute__((cold, noinline)) int rect_to_image_draw(int xl, int yl, int xh, int yh, unsigned tile, u32 hs, u32 hd) {
    int x0 = xl >> 2, y0 = yl >> 2, x1 = xh >> 2, y1 = yh >> 2;
    const int* const sc = pm_gpu_sci_raw(); /* NC0S */
    if (x0 < sc[0]) x0 = sc[0];
    if (y0 < sc[1]) y0 = sc[1];
    if (x1 > sc[2]) x1 = sc[2];
    if (y1 > sc[3]) y1 = sc[3];
    float s0 = (float)(s16)(hs >> 16) / 32.f;
    float t0 = (float)(s16)(hs & 0xffff) / 32.f;
    float dsdx = (float)(s16)(hd >> 16) / 1024.f;
    float dtdy = (float)(s16)(hd & 0xffff) / 1024.f;
    float sl = (float)nd_txw.tst1.tile_sz[tile][0] / 4.f, tl = (float)nd_txw.tst1.tile_sz[tile][1] / 4.f;
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            float s = s0 + dsdx * (float)(x - (xl >> 2)) - sl;
            float t = t0 + dtdy * (float)(y - (yl >> 2)) - tl;
            int ts = (int)s;
            (void)t;
            if (ts < 0) ts = 0;
            /* A TLUT in TMEM holds each entry four times in a row. One row only. */
            unsigned word = nd_txw.tst1.tile_tmem[tile] + (unsigned)(ts >> 2);
            unsigned entry = word - 256u;
            if (entry > 255u) continue;
            float tx[4], none[4] = { 0, 0, 0, 0 }, o[4];
            pal_rgba(nd_tm.tlut_pal[entry >> 4], entry & 15u, tx);
            cc_cycle1(tx, none, o);
            unsigned r = (unsigned)(o[0] * 31.f + .5f), g = (unsigned)(o[1] * 31.f + .5f),
                     b = (unsigned)(o[2] * 31.f + .5f), a = o[3] >= .5f;
            unsigned c = (r << 11) | (g << 6) | (b << 1) | a;
            u8* d = (u8*)nd_tgt.img + ((size_t)y * (size_t)nd_tgt.stride + (size_t)x) * 2u;
            d[0] = (u8)(c >> 8);
            d[1] = (u8)c;
        }
    }
    pm_tex_invalidate(nd_tgt.img, 64);
    return 1;
}

__attribute__((noinline)) int rect_to_image(int xl, int yl, int xh, int yh, unsigned tile, u32 hs, u32 hd) {
    if (!nd_tgt.img || (nd_tgt.kind & NDK_CFB) || tile >= 8 || nd_txw.tst1.tile_tmem[tile] < 256) return 0;
    return rect_to_image_draw(xl, yl, xh, yh, tile, hs, hd); /* HCCUT2: the drawing body is cold */ }

/* D03: a draw_box window with the bg_tile pattern. The combiner is (PRIM - ENV) * (TEXEL0 * TEXEL1) + ENV, alpha
 * TEXEL1: tile 0 is the wrapped pattern, tile 1 the corner image, clamped, so its edge texels make the border.
 * The PICA path binds one texture, so the product TEXEL0 * TEXEL1 (colour) and TEXEL1 alpha are composed on the
 * CPU into an RGBA texture (cached by content, 128 x 128 pixel chunks), then drawn with (PRIM - ENV) * texel + ENV.
 * Returns 1 if drawn. */
static unsigned char box_buf[128 * 128 * 4];
extern int box_pat; /* the former pm_gbi.c: the 2-cycle window with a pattern in tile 0 */
__attribute__((cold, noinline)) int box_pattern_rect(int xl, int yl, int xh, int yh, u32 hs, u32 hd) {
    int X0 = xl >> 2, Y0 = yl >> 2, X1 = xh >> 2, Y1 = yh >> 2; /* exclusive lower right, 1-cycle mode */
    float s0 = (float)(s16)(hs >> 16) / 32.f, t0 = (float)(s16)(hs & 0xffff) / 32.f;
    float dsdx = (float)(s16)(hd >> 16) / 1024.f, dtdy = (float)(s16)(hd & 0xffff) / 1024.f;
    unsigned char tst[4];
    if (!box_pat || !ND_BTD(0)->valid || !ND_BTD(1)->valid || !ND_BTD(0)->src || !ND_BTD(1)->src) return 0;
    if (!tile_texel(0, 0, 0, tst) || !tile_texel(1, 0, 0, tst)) return 0;
    /* HUD3: with wide the frame shows game x -40..359 (px maps x to 40 + x). A window that reaches into the side strips is composed there too, so its border and
     * corners sit where draw_box puts them. Clipped at 0 and 320, the chunk on the game edge took the edge rule of tex_raw_rect, which extends s past the
     * clamped composite: the corner column 0 (the light border texel) smeared over the 40 px strip as a yellow bar. */
    const int xlo = (pm_wide && (nd_tgt.kind & NDK_CFB)) ? -40 : 0, xhi = (pm_wide && (nd_tgt.kind & NDK_CFB)) ? 360 : 320;
    int cx0 = X0 < xlo ? xlo : X0, cy0 = Y0 < 0 ? 0 : Y0, cx1 = X1 > xhi ? xhi : X1, cy1 = Y1 > 240 ? 240 : Y1;
    pm_gpu_flush();
    pm_gpu_set_combine(5);
    nd_sr_forget(); /* DIP2; NCS3: sc_ok stays, the end note compares */
    for (int ys = cy0; ys < cy1; ys += 128) {
        for (int xs = cx0; xs < cx1; xs += 128) {
            int cw = cx1 - xs < 128 ? cx1 - xs : 128, ch = cy1 - ys < 128 ? cy1 - ys : 128;
            int sa = (int)__builtin_floorf(s0 + dsdx * (float)(xs - X0));
            int ta = (int)__builtin_floorf(t0 + dtdy * (float)(ys - Y0));
            unsigned key = 2166136261u;
            unsigned parts[] = { (unsigned)ND_BTD(0)->src, (unsigned)ND_BTD(1)->src, (unsigned)ND_BTD(0)->x0, (unsigned)ND_BTD(0)->y0, (unsigned)ND_BTD(1)->x0,
                                 (unsigned)ND_BTD(1)->y0, (unsigned)(ND_BTD(0)->w | ND_BTD(0)->h << 8 | ND_BTD(1)->w << 16 | ND_BTD(1)->h << 24),
                                 (unsigned)(ND_BTD(0)->fmt | ND_BTD(0)->siz << 3 | ND_BTD(1)->fmt << 6 | ND_BTD(1)->siz << 9), (unsigned)sa, (unsigned)ta,
                                 hd, (unsigned)(cw | ch << 8), (unsigned)ND_BTD(0)->stride | (unsigned)ND_BTD(1)->stride << 16 };
            for (unsigned k = 0; k < sizeof parts / sizeof parts[0]; k++) key = (key ^ parts[k]) * 16777619u;
            if (!pm_tex_load_rgba8(box_buf, key, cw, ch, NULL)) {
                for (int y = 0; y < ch; y++) {
                    for (int x = 0; x < cw; x++) {
                        int S = (int)__builtin_floorf(s0 + dsdx * (float)(xs + x - X0));
                        int T = (int)__builtin_floorf(t0 + dtdy * (float)(ys + y - Y0));
                        unsigned char a[4], b[4];
                        tile_texel(0, S - ND_BTD(0)->x0, T - ND_BTD(0)->y0, a);
                        tile_texel(1, S - ND_BTD(1)->x0, T - ND_BTD(1)->y0, b);
                        unsigned char* d = &box_buf[(y * cw + x) * 4];
                        d[0] = (unsigned char)(a[0] * b[0] / 255u);
                        d[1] = (unsigned char)(a[1] * b[1] / 255u);
                        d[2] = (unsigned char)(a[2] * b[2] / 255u);
                        d[3] = b[3];
                    }
                }
                if (!pm_tex_load_rgba8(box_buf, key, cw, ch, box_buf)) { return 0; } /* NWS1 */
            }
            int tw = 1, th = 1;
            pm_tex_size(&tw, &th);
            pm_gpu_tex_rect(xs, ys, xs + cw - 1, ys + ch - 1, 0.f, 0.f, (float)cw / (float)tw, (float)ch / (float)th);
        }
    }
    nd_bo.cur = -1; /* the bound texture is the composite */
    ens_clear();
    return 1;
}

/* HC7 (plan_hotcode HC7): the rare arms of nd_trect_draw are helpers, cold or noinline, so the fast body holds the common path only. Each helper is the
 * old block with the same expressions in the same order (byte-equal by construction). */
static int nd_texlog_on = -1; /* texlog debug switch: -1 until the first texrect that needs it */
__attribute__((noinline, cold)) static void nd_texrect_depth(u32 hs) {
    pm_depth_query(nd_txw.timg, (int)((s16)(hs >> 16) >> 5), pm_gpu_sci_raw()[0]);
}
__attribute__((noinline, cold)) static void nd_texrect_log(int xl, int yl, int xh, int yh) { /* NWS4B */
    /* FB3 debug switch texlog: one line per texrect: size, combine, render and tile formats, z source, alpha compare (ball debug) */
    if (nd_texlog_on < 0) nd_texlog_on = pm_debug_has("texlog");
    if (nd_texlog_on) pm_log_d("texlog f%u rect %d,%d-%d,%d w%d h%d cyc %u rm %08x zsrc %d ac %u tile0 %d/%d tile1 %d/%d valid1 %d",
                               pm_frame_count(), xl / 4, yl / 4, xh / 4, yh / 4, (xh - xl) / 4 + 1, (yh - yl) / 4 + 1, (nd_ap->in.omode_h >> G_MDSFT_CYCLETYPE) & 3, /* NWS4B */
                               (unsigned)nd_ap->oml, (nd_ap->oml >> G_MDSFT_ZSRCSEL) & 1, (nd_ap->oml >> 0) & 3, nd_txw.tst1.tile_fmt[0], nd_txw.tst1.tile_siz[0], nd_txw.tst1.tile_fmt[1], nd_txw.tst1.tile_siz[1], nd_txw.td[1].valid); /* NWS4B */
}
/* COPY cycle: the RDP writes 4 pixels per cycle, so dsdx counts 4 texels per pixel (4.0 = 1:1). The lower right corner is inclusive, one more pixel
 * (as in libultraship). PT06: the lower edge is inclusive too. BG1/BG2 oracle plan 2, fix 1: the pixel span is the RDP one. */
__attribute__((noinline)) static void nd_texrect_copy_span(int xl, int yl, int xh, int yh, int tw, int th, float* dsdx, float* dtdy, float* s0, float* t0,
                                                           int* rx0, int* ry0, int* rx1, int* ry1, float* width, float* height) {
    *dsdx /= 4.f;
    *rx0 = (xl + 3) >> 2; *ry0 = (yl + 3) >> 2; *rx1 = xh >> 2; *ry1 = yh >> 2;
    *s0 += *dsdx * (float)(*rx0 * 4 - xl) * 0.25f / (float)tw;
    *t0 += *dtdy * (float)(*ry0 * 4 - yl) * 0.25f / (float)th;
    *width = (float)(*rx1 - *rx0 + 1);
    *height = (float)(*ry1 - *ry0 + 1);
}
/* BG1 cause 3: a NOMASK tile (mask 0) clamps at its lower edge, as the RDP does. The end is the tile lrs (10.2, inclusive) plus one texel, minus the uls part. */
__attribute__((noinline)) static void nd_texrect_copy_clamp(int xl, int yl, int xh, int yh, int rtile, int tw, int th, float s0, float t0, float* s1, float* t1) {
    float s1pre = *s1, t1pre = *t1;
    if (!ND_BWR(rtile)[2] && *s1 > s0) { float smax = ((float)(ND_BSZ(rtile)[2] >> 2) + 1.f - (float)nd_bo.x0 - nd_bo.fx) / (float)tw; if (*s1 > smax) *s1 = smax; }
    if (!ND_BWR(rtile)[3] && *t1 > t0) { float tmax = ((float)(ND_BSZ(rtile)[3] >> 2) + 1.f - (float)nd_bo.y0 - nd_bo.fy) / (float)th; if (*t1 > tmax) *t1 = tmax; }
    if (PMDL("bgclamp") && pm_frame_count() >= 100u && pm_frame_count() <= 160u) {
        static int nbc = 0;
        if (nbc < 400) { nbc++; pm_log_d("bgclamp f%u rect %d,%d-%d,%d s %.2f>%.2f t %.2f>%.2f tex %dx%d mask %u %u lrs %d lrt %d ux %d fx %.2f", pm_frame_count(), xl / 4, yl / 4, xh / 4, yh / 4, s1pre * tw, *s1 * tw, t1pre * th, *t1 * th, tw, th, (unsigned)ND_BWR(rtile)[2], (unsigned)ND_BWR(rtile)[3], ND_BSZ(rtile)[2], ND_BSZ(rtile)[3], nd_bo.x0, nd_bo.fx); }
    }
}
static unsigned char rc_sn; /* NDR1C: the rectangle in progress has a live snap */
static void rc_render(void) { if (rc_sn) nd_snap_render(); } /* NDR1C; NCS3; NWS2 */
/* MERLON: the ball rectangle (G_ZS_PRIM, depth compare) reads the texel S - SL through the tile mask, then tests the primitive depth. */
__attribute__((noinline, cold)) static void nd_texrect_zprim(int rx0, int ry0, int ex, int ey, float* s0, float* t0, float* s1, float* t1, u32 hs,
                                                              float ms, float mt, int tw, int th, int rtile) { /* NWS4B */
    if (pm_tex_off_idx() >= 0) {
        const float ps = wrap_period_shift((float)(s16)(hs >> 16) / 32.f * ms, ND_BSZ(rtile)[0], ND_BWR(rtile)[0], ND_BWR(rtile)[2], (*s1 - *s0) * (float)tw);
        const float pt = wrap_period_shift((float)(s16)(hs & 0xffff) / 32.f * mt, ND_BSZ(rtile)[1], ND_BWR(rtile)[1], ND_BWR(rtile)[3], (*t1 - *t0) * (float)th);
        *s0 -= ps / (float)tw; *s1 -= ps / (float)tw; *t0 -= pt / (float)th; *t1 -= pt / (float)th;
    }
    rc_render();
    pm_gpu_tex_rect_z(rx0, ry0, ex, ey, *s0, *t0, *s1, *t1, (float)nd_ap->primz / 32767.f); /* NWS4B */
}
/* The texture folded over a mirrored or wrapped off-screen tile: one quad per fold segment. 1 when drawn. */
__attribute__((noinline, cold)) static int nd_texrect_fold(int rx0, int ry0, int ex, int ey, float s0, float t0, float s1, float t1, int tw, int th) {
    FoldSeg fs[8], ft[8];
    int ns = fold_axis(rx0, (float)(ex + 1 - rx0), s0 * tw, s1 * tw, (float)tw, 0, 1, fs);
    int nt = fold_axis(ry0, (float)(ey + 1 - ry0), t0 * th, t1 * th, (float)th, 0, 1, ft);
    if (!(ns && nt)) return 0;
    for (int a = 0; a < ns; a++)
        for (int c = 0; c < nt; c++)
            pm_gpu_tex_rect(fs[a].p0, ft[c].p0, fs[a].p1 - 1, ft[c].p1 - 1, fs[a].u0, ft[c].u0, fs[a].u1, ft[c].u1);
    return 1;
}

__attribute__((noinline)) void nd_trect_draw(u32 w0, u32 w1, u32 hs, u32 hd) { /* NWS4B */
    const unsigned char sn_armed = nd_snap_arm; nd_snap_arm = 0; /* NDR1B: compared after the fold */
    rc_sn = nd_snap_live; /* NDR1C */
    nd_rect_tex_n++;
    int xh = (int)((w0 >> 12) & 0xfff);
    int yh = (int)(w0 & 0xfff);
    int xl = (int)((w1 >> 12) & 0xfff);
    int yl = (int)(w1 & 0xfff);
    if (xh & 0x800) xh |= ~0xfff;
    if (yh & 0x800) yh |= ~0xfff;
    if (xl & 0x800) xl |= ~0xfff;
    if (yl & 0x800) yl |= ~0xfff;
    /* F03: the decomp copies one z-buffer pixel into DepthCopyBuffer[id] (scissor x0 = id). Read the PICA depth. */
    if (nd_tgt.kind & NDK_DEPTHQ) { nd_texrect_depth(hs); return; }
    if (rect_to_image(xl, yl, xh, yh, (w1 >> 24) & 7, hs, hd)) { return; }
    if (nd_texlog_on != 0) nd_texrect_log(xl, yl, xh, yh);
    /* B5: a texrect into the z-buffer image without G_ZS_PRIM copies colour (underwater strips of the frame): a slot keyed by the z-buffer address */
    zcol = nd_tgt.siz == 2 && (nd_tgt.kind & (NDK_ZERO | NDK_INZ)) && !(nd_ap->oml & (1u << G_MDSFT_ZSRCSEL)); /* NWS4B */
    if (zcol) { zslot_on = 1; rc_render(); }
    else if (ND_ROLE(0) == ROLE_SLOT) rc_render(); /* FX2a: a texrect into an off-screen slot takes its own blender (flame passes: CLD_SURF2 is an alpha blend, OPA_SURF2 a write). The render state came from the last triangle before. */
    nd_img_check();
    if (sn_armed) nd_snapchk_tri(); /* NDR1B: the compare, then the snap combine */
    else if (rc_sn) nd_snap_comb(); /* NDR1C */
    if (rc_sn) nd_snap_rlog(); /* NDR1C */
    rc_render(); /* V25: the rectangle carries the blender, depth and alpha test of its own mode */
    nd_bsrc = rc_sn ? nd_snap_cur_b() : nd_ap->b; /* NDR1C: the tile words of the snap; NC0C; NC0T2: moved before the box test */
    nd_bsrc_chk(nd_bsrc, 3u);
    if (box_pat && ND_BTD(0)->valid && ND_BTD(1)->valid && box_pattern_rect(xl, yl, xh, yh, hs, hd)) { nd_bsrc = NULL; return; } /* NC0T2 */
    /* V23: the texrect names its tile. The pause map draws its path dots with tile 1 (the small marker). Tile 0 holds the big location circle. */
    int rtile = (nd_ap->in.use_t1 || (((w1 >> 24) & 7) == 1 && ND_BTD(1)->valid)) ? 1 : 0; /* NWS4B */
    if (!rtile) gp3_t0_surv();
    nd_tile_bind(rtile);
    dual_bind();
    int tw = 1, th = 1;
    pm_tex_size(&tw, &th);
    /* V12b: the tile shift scales a texrect coordinate too (bulb glow uses shift 1 1). It applies after the interpolation, so it scales the step as well. */
    float ms = shift_mul(ND_BSH(rtile)[0]);
    float mt = shift_mul(ND_BSH(rtile)[1]);
    float s0 = ((float)(s16)(hs >> 16) / 32.f * ms - (float)nd_bo.x0 - nd_bo.fx) / (float)tw;
    float t0 = ((float)(s16)(hs & 0xffff) / 32.f * mt - (float)nd_bo.y0 - nd_bo.fy) / (float)th;
    float dsdx = (float)(s16)(hd >> 16) / 1024.f * ms;
    float dtdy = (float)(s16)(hd & 0xffff) / 1024.f * mt;
    float width = (float)(xh - xl) / 4.f;
    float height = (float)(yh - yl) / 4.f;
    /* BG1/BG2 oracle plan 2, fix 1: the pixel span is the RDP one (first pixel whose left edge is at or after xl, last whose left edge is at or before xh; arithmetic shifts). Multiples of 4 give the old values. COPY only (the sky). */
    int rx0 = xl / 4, ry0 = yl / 4, rx1 = xh / 4, ry1 = yh / 4;
    const int copy = ((nd_ap->in.omode_h >> G_MDSFT_CYCLETYPE) & 3) == 2; /* NWS4B */
    if (copy) nd_texrect_copy_span(xl, yl, xh, yh, tw, th, &dsdx, &dtdy, &s0, &t0, &rx0, &ry0, &rx1, &ry1, &width, &height);
    float s1 = s0 + dsdx * width / (float)tw;
    float t1 = t0 + dtdy * height / (float)th;
    if (copy) nd_texrect_copy_clamp(xl, yl, xh, yh, rtile, tw, th, s0, t0, &s1, &t1);
    t1_fold(s0 < s1 ? s0 : s1, s0 < s1 ? s1 : s0, t0 < t1 ? t0 : t1, t0 < t1 ? t1 : t0);
    {
        /* pm_gpu_tex_rect takes an inclusive lower right pixel. COPY mode rectangles are inclusive (width += 1
         * above). In 1-cycle and 2-cycle mode the lower right edge is exclusive: without this the quad was one
         * pixel too wide and stretched its texture. A previous-frame blur drawn every frame zoomed in. */
        int ex = rx1, ey = ry1;
        if (!copy) { ex -= 1; ey -= 1; }
        if (ex >= rx0 && ey >= ry0) {
            /* B3: the decal after a case 6 model (mac_01 crystal ball) is a G_ZS_PRIM texrect: it tests the primitive depth like the X01 fill */
            if ((nd_ap->oml & (1u << G_MDSFT_ZSRCSEL)) && (nd_ap->oml & 0x10u) && (nd_ap->geom & G_ZBUFFER)) { /* NWS4B */
                nd_texrect_zprim(rx0, ry0, ex, ey, &s0, &t0, &s1, &t1, hs, ms, mt, tw, th, rtile);
                goto rect_done; /* MERLON: the rectangle is drawn once, with its depth test. The fall-through drew it again with no depth (the crystal ball square through the walls) */
            }
            if (pm_tex_off_idx() >= 0 && (ND_BWR(rtile)[0] & 3) == 3 && (ND_BWR(rtile)[1] & 3) == 3 && ND_BWR(rtile)[2] && ND_BWR(rtile)[3] &&
                (1 << ND_BWR(rtile)[2]) == tw && (1 << ND_BWR(rtile)[3]) == th) {
                if (nd_texrect_fold(rx0, ry0, ex, ey, s0, t0, s1, t1, tw, th)) goto rect_done;
            }
            pm_gpu_tex_rect(rx0, ry0, ex, ey, s0, t0, s1, t1);
        }
    }
    rect_done:
    nd_bsrc = NULL; /* NDR1C */
    zcol = 0;
    return;
}

/* HC7 (plan_hotcode HC7): the rare arms of nd_frect_draw are cold helpers; the common path is the 1-cycle/fill/2-cycle body. Same expressions, same order. */
__attribute__((noinline, cold)) static void nd_fillrect_cpu(int ulx, int uly, int lrx, int lry) {
    /* D03: the pause screen extracts per-pixel edge coverage of the scene into a frame buffer with
     * the VISCVG render mode (the RDP writes it as the pixel alpha bits). The PICA has no edge
     * coverage, so every pixel is a full pixel: write the full-coverage value (gray, alpha 1) to
     * that memory and draw nothing on the screen. The game filter then leaves each pixel as is. */
    unsigned short* d = (unsigned short*)nd_tgt.img;
    /* PAUSEOPEN: no CPU readback here. The picture is the GPU copy (background_gfx.c SHOW_PAUSED, pm_gpu_want_prev) */
    for (int y = uly < 0 ? 0 : uly; y <= lry && y < 240; y++)
        for (int x = ulx < 0 ? 0 : ulx; x <= lrx && x < nd_tgt.stride; x++) d[y * nd_tgt.stride + x] = 0x8421;
}
__attribute__((noinline, cold)) static void nd_fillrect_zs(int ulx, int uly, int lrx, int lry, unsigned color) { /* NWS4B */
    /* X01: a fill rect with depth compare and G_ZS_PRIM tests the primitive depth against the depth buffer */
    if (nd_snap_live) nd_snap_render(); /* NCS3 */
    pm_gpu_fill_rect_z(ulx, uly, lrx, lry, color, (float)nd_ap->primz / 32767.f); /* NWS4B */
}

__attribute__((noinline)) void nd_frect_draw(u32 w0, u32 w1) { /* NWS4B */
    nd_rect_fill_n++;
#define FILL_SX10(v) ((int)(((v) & 0x3ffu) << 22) >> 22) /* signed 10-bit field: a left edge at x < 0 stays negative (HUDB1: unsigned wrap made ul > lr and swapped a full-width band) */
    int lrx = FILL_SX10(w0 >> 14);
    int lry = FILL_SX10(w0 >> 2);
    int ulx = FILL_SX10(w1 >> 14);
    int uly = FILL_SX10(w1 >> 2);
    if ((w1 & ND_NR_ANCHOR) && pm_interp_repl) { lrx++; lry++; nd_anchor_px(1, &ulx, &uly, &lrx, &lry); lrx--; lry--; } /* INTERP9: an anchor edge maps in the t = 0.5 pass */
    if (ND_ROLE(1) == ROLE_CPUFILL) { nd_fillrect_cpu(ulx, uly, lrx, lry); return; }
    if (ND_ROLE(1) == ROLE_DEPTH) { /* B3: case 5, the z-buffer clear is a depth write */
        pm_gpu_fill_depth(ulx, uly, lrx, lry, depth_of_word(nd_ap->fill)); /* NWS4B */
        return;
    }
    /* HUDB1: the lower right corner of a fill is inclusive only in G_CYC_FILL and G_CYC_COPY. 1-cycle and 2-cycle fills cover [ul, lr). */
    if (((nd_ap->in.omode_h >> G_MDSFT_CYCLETYPE) & 3) < 2) { /* NWS4B */
        lrx--;
        lry--;
        if (lrx < ulx || lry < uly) return; /* empty rectangle */
    }
    /* FILL cycle uses the fill register. 1-cycle fills (screen fades) use primitive color. */
    const unsigned char fsn = nd_snap_live; if (fsn) nd_snapchk_tri(); /* NAT2H: the combine of the fill snap; NAT4D: moved above color, the adopt sets prim and fill */
    unsigned color = (((nd_ap->in.omode_h >> G_MDSFT_CYCLETYPE) & 3) == 3) /* NWS4B */
        ? rgba_from_5551(nd_ap->fill & 0xffff) : nd_ap->in.prim; /* NWS4B */
    nd_img_check();
    if (((nd_ap->in.omode_h >> G_MDSFT_CYCLETYPE) & 3) != 3) { if (fsn) nd_snap_render(); } /* PT71: a 1-cycle fill carries the blender of its mode (the choice box fill fades with its prim alpha), not the state of the last draw */ /* NCS3 */ /* NWS4B */
    pm_gpu_set_replace(((nd_ap->in.omode_h >> G_MDSFT_CYCLETYPE) & 3) == 3); /* NWS4B */
    if ((nd_ap->oml & (1u << G_MDSFT_ZSRCSEL)) && (nd_ap->oml & 0x10u) && (nd_ap->geom & G_ZBUFFER)) /* NWS4B */
        nd_fillrect_zs(ulx, uly, lrx, lry, color);
    else
        pm_gpu_fill_rect(ulx, uly, lrx, lry, color);
    pm_gpu_set_replace(0);
    return;
}
