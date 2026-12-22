/* nd_direct_test.c: host test of the direct-draw helpers (nd_direct.c): the pso decision cache and the state a bind leaves. The walker functions it
 * calls are stubs that count their calls; nd_direct.c is included so the test reads its decision entries. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "ultra64.h"
#include "nd.h"
#include "nd_int.h"
#include "nd_api.h"
#include "pm_gpu.h"
#include "pm_tex.h"
#include "pm_port.h"
#include "../src/nd_direct.c"
#define nd_direct_bind(...) (ap_sync(), nd_direct_bind(__VA_ARGS__)) /* NWS4D */
#define nd_direct_ready() (ap_sync(), nd_direct_ready())
#define nd_direct_rect(...) (ap_sync(), nd_direct_rect(__VA_ARGS__))
#define nd_direct_quad(...) (ap_sync(), nd_direct_quad(__VA_ARGS__))
#define nd_direct_end() (ap_sync(), nd_direct_end())
/* NWS4B: nd_direct.c reads the applied snap (nd_ap). The host has no nd_snap.c: nd_ap is a stub snap that ap_sync (run before each nd_direct call below) fills from nd_txw. */
static NdSnapChk ap_stub;
const NdSnapChk* nd_ap = &ap_stub;
NdGs* nd_gs; /* NC0R: no static call on the host */
static unsigned t_oml; /* NC0R: the other mode low word of the stub snap (nd_c0 no longer holds it) */
NdTxw nd_txw; /* NC0T2: the link of the texture register (was NdC0 nd_c0) */
int pm_drec_now(void) { return 1; }
extern int dual_on; extern unsigned keyc, keys;
static void ap_sync(void) {
    memset(&ap_stub, 0, sizeof ap_stub);
    ap_stub.in.w0 = nd_gm.cw0; ap_stub.in.w1 = nd_gm.cw1; ap_stub.in.omode_h = nd_gm.omh; ap_stub.oml = t_oml;
    ap_stub.in.prim = nd_gm.prim; ap_stub.plod = nd_gm.plod; ap_stub.in.env = nd_gm.env;
    ap_stub.in.dual_on = dual_on; ap_stub.in.key_c = keyc; ap_stub.in.key_s = keys;
}

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL nd_direct line %d\n", __LINE__); fails++; } } while (0)

void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_evt(const char* fmt, ...) { (void)fmt; } /* NAT5D: link stub for the census line in nd_direct.c */
NdBo nd_bo; /* NC0T1 */
unsigned pm_frame_count(void) { return 0; }
void pm_fatal_stop(const char* msg) { printf("FAIL nd_direct fatal %s\n", msg); exit(1); }

NdGm nd_gm; /* NC0M */
int dual_on, box_prod, box_pat, box_folded, comb_set, comb_alpha_shade, plan_active, leg_mode, comb_mode5, rm_frame;
NdTgt nd_tgt;
int zcol;
void pm_zbuf_need(void) {}
unsigned keyc, keys, conv_k4, gv_epoch;
int ls_use, ls_why, ls_cyc, ls_dual, ls_frame; int sl_const, sl_env; unsigned sl_cc; /* NREC2B */
int pm_comb_vprim;
PmPlan cur_plan;
M1Rec m1;
struct TszLast tsz_last;

static int n_decide, n_prim, n_plan, n_leg, n_const, n_rect, n_forget, n_flush, n_filter, n_end_clear;
static unsigned last_prim, last_const, last_leg;
static int last_rect[4];
static float last_st[4];
static int fake_aux = -1;
/* the role comes from the target record (nd_tgt_role): MAIN = no image, SLOT = an image that is not a frame buffer */
static void fake_role_set(int r) { nd_tgt.img = NULL; nd_tgt.siz = 2; nd_tgt.kind = r == ROLE_MAIN ? NDK_NULL : 0; }

void comb_in_walker(NdCombIn* in) { memset(in, 0, sizeof *in); in->w0 = nd_gm.cw0; in->w1 = nd_gm.cw1; in->omode_h = nd_gm.omh; }
void nd_comb_dec(const NdCombIn* in, NdCombOut* out) {
    n_decide++;
    memset(out, 0, sizeof *out);
    out->cyc = (int)((in->omode_h >> G_MDSFT_CYCLETYPE) & 3u);
    if (in->w0 == 0xfc000001u) { out->plan_on = 1; out->plan.uses_tex1 = 1; out->leg = 8; return; } /* reads tile 1: not statable */
    if (in->w0 == 0xfc000002u) { out->plan_on = 1; out->leg = 8; return; }
    if (in->w0 == 0xfc000003u) { out->cc_on = 1; out->cc = 0x11223344u; out->leg = 4; return; }
    out->leg = 2;
}
int nd_cw_box_prod(uint32_t w0, uint32_t w1) { (void)w0; (void)w1; return box_prod; } /* NWS2 */
extern unsigned nd_snap_render_n; /* NAT2A */
void nd_sr_forget(void) { n_forget++; }
void ens_clear(void) { n_end_clear++; }
int pm_is_cfb(const void* p) { return p != NULL; }
int pm_tex_aux_off_idx(void) { return fake_aux; }
void pm_tex_set_filter(int linear) { (void)linear; n_filter++; }
void pm_gpu_flush_at(int line) { (void)line; n_flush++; }
void pm_gpu_set_prim(unsigned rgba, unsigned lod) { (void)lod; n_prim++; last_prim = rgba; }
void pm_gpu_set_const(unsigned rgba) { n_const++; last_const = rgba; }
void pm_gpu_set_env(unsigned rgba) { (void)rgba; }
void pm_gpu_set_replace(int on) { (void)on; }
void pm_gpu_fill_rect(int x0, int y0, int x1, int y1, unsigned rgba) { (void)x0; (void)y0; (void)x1; (void)y1; (void)rgba; }
void pm_comb_colours(PmPlan* p, unsigned prim, unsigned env, unsigned plod, unsigned key, unsigned ks) { (void)p; (void)prim; (void)env; (void)plod; (void)key; (void)ks; }
void pm_gpu_plan_key(unsigned w0, unsigned w1, int two, int t1only, int dblend) { (void)w0; (void)w1; (void)two; (void)t1only; (void)dblend; } /* KAMEK2: dblend */
void pm_gpu_set_plan(const PmPlan* p) { (void)p; n_plan++; }
void pm_gpu_set_combine(int mode) { n_leg++; last_leg = (unsigned)mode; }
int const_rgb_tex_alpha(unsigned* out) { *out = 0xaabbccddu; return 1; }
int nd_tex_bind_desc(const NdBindDesc* d, int n) { (void)d; (void)n; return 0; }
/* S5TRECT: the window call of nd_trect_run records its arguments; the list ops count their calls (nd_walk.c and nd_gx_w are not linked here) */
static int n_win, n_gx, n_walk;
static int win_a[9];
int nd_tex_win_desc(NdBindDesc* o, const void* timg, int timg_stride, unsigned fmt, unsigned siz, const unsigned wrap[4], int ldx, int ldy, int ldw, int ldh,
                    int uls, int ult, int lrs, int lrt, const void* pal, int pal_n) {
    n_win++;
    memset(o, 0, sizeof *o);
    o->src = timg; o->pal = pal; o->pal_n = pal_n; o->fmt = fmt; o->siz = siz; o->stride = timg_stride; o->x0 = ldx; o->y0 = ldy; o->w = ldw; o->h = ldh;
    o->wrap[0] = wrap[0]; o->wrap[1] = wrap[1]; o->wrap[2] = wrap[2]; o->wrap[3] = wrap[3];
    win_a[0] = timg_stride; win_a[1] = ldx; win_a[2] = ldy; win_a[3] = ldw; win_a[4] = ldh; win_a[5] = uls; win_a[6] = ult; win_a[7] = lrs; win_a[8] = lrt;
    return 1;
}
static uint32_t gx_log[16][2];
void nd_gx_w(Gfx* g, uint32_t w0, uint32_t w1) { (void)g; if (n_gx < 16) { gx_log[n_gx][0] = w0; gx_log[n_gx][1] = w1; } n_gx++; }
void nd_ds_feed(const uint32_t* u, unsigned n) { (void)u; (void)n; }
void nd_ds_feed_dir(const uint32_t* u, unsigned n) { nd_ds_feed(u, n); } /* NST2J: the page left this stub out (nd_direct.c calls it) */
NdDs nd_ds; /* NDR2A: nd_dir_prim1 and nd_dir_rec read it */
void nd_rec_napi_s(NdNapiRun run, const void* rec, unsigned units) { (void)run; (void)rec; (void)units; }
__attribute__((weak)) void nd_uq_sync(void) { } /* L1Q1: no setter queue in this test (nd_rec.c is not linked) */
void nd_snap_pso(const NdPsoN64* p, uint32_t prim, uint32_t env) { (void)p; (void)prim; (void)env; }
static int snap_none; static NdCombOut snap_o;
const NdCombOut* nd_snap_dir_o(void) { NdCombIn in; if (snap_none) return NULL; comb_in_walker(&in); nd_comb_dec(&in, &snap_o); return &snap_o; } /* NDR2D: the decision core 1 would snap */
unsigned char nd_snap_live; /* NDR2A */
/* nd_rec.c is not linked here; NST2E feeds (nd_fill_feed, nd_trect_feed) */
/* NSTREAM3: the native record runner of the direct fallbacks (nd_walk.c); the same count as the op walker */
void nd_nr_exec(const uint32_t* q, unsigned n) { (void)q; n_walk += (int)n; }
static int n_alt; void nd_alt_run(const uint32_t* ab) { (void)ab; n_alt++; } /* NAT5R */
void nd_rec_alt(NdNapiRun run, const void* rec, unsigned units, int s, const uint32_t* au, unsigned an, int lost) { (void)run; (void)rec; (void)units; (void)s; (void)au; (void)an; (void)lost; } /* NAT5R */
void nd_rec_alt_raw(NdNapiRun run, const void* rec, unsigned units, int s, const uint32_t* au, unsigned an) { (void)run; (void)rec; (void)units; (void)s; (void)au; (void)an; } /* NAT5T */
void gp3_t0_surv(void) {}
unsigned pm_gbi_cur_op; /* NAPI3B: the glyph draw (nd_glyph_draw) is not run by this test, its callees are stubs */
void nd_tex_bind_glyph(uint32_t r, uint32_t p, int t, int w, int h) { (void)r; (void)p; (void)t; (void)w; (void)h; }
void nd_img_check(void) {}
void nd_tile_bind(int n) { (void)n; }
void dual_bind(void) {}
void pm_tex_size(int* w, int* h) { *w = 32; *h = 16; }
void pm_gpu_tex_rect(int x0, int y0, int x1, int y1, float s0, float t0, float s1, float t1) {
    n_rect++;
    last_rect[0] = x0; last_rect[1] = y0; last_rect[2] = x1; last_rect[3] = y1;
    last_st[0] = s0; last_st[1] = t0; last_st[2] = s1; last_st[3] = t1;
}

/* S5CHUDA: the walker functions of nd_direct_quad log their arguments in call order */
int tri_prep_ok;
static u32 q_log[8][4];
static int q_n, q_prep[8];
void nd_xf_load(u32 w0, u32 w1, u32 hdr) { q_log[q_n][0] = 1; q_log[q_n][1] = w0; q_log[q_n][2] = w1; q_log[q_n][3] = hdr; q_n++; }
void nd_geom_vtx(u32 w0, u32 w1, const NdW2* list, uint32_t geom, uint32_t tss) { (void)list; (void)geom; (void)tss; q_log[q_n][0] = 2; q_log[q_n][1] = w0; q_log[q_n][2] = w1; q_n++; }
void draw_tri(unsigned w) { q_prep[q_n] = tri_prep_ok; q_log[q_n][0] = 3; q_log[q_n][1] = w; q_log[q_n][3] = pm_gbi_cur_op; q_n++; }
void nd_xf_popb(u32 w1) { q_log[q_n][0] = 4; q_log[q_n][2] = w1; q_n++; }

int main(void) {
    NdPsoN64 a = { 0xfc000010u, 0x11111111u, 0x00504340u, 0x0u, 0xf000u };
    NdPsoN64 b = { 0xfc000011u, 0x22222222u, 0x00552048u, 0x0u, 0xf000u };
    NdPsoN64 t1 = { 0xfc000001u, 0u, 0x00504340u, 0u, 0u };
    NdPsoN64 pl = { 0xfc000002u, 0u, 0x00504340u, 0u, 0u };
    NdPsoN64 cc = { 0xfc000003u, 0u, 0x00504340u, 0u, 0u };
    NdPso ia, ib, it1, ipl, icc;
    memset(&nd_txw, 0, sizeof nd_txw);
    memset(&nd_gm, 0, sizeof nd_gm); /* NC0M: the memo resets with nd_c0 */
    t_oml = 0x5u;
    comb_set = 1;
    ia = nd_pso_n64(&a); ib = nd_pso_n64(&b);
    CHECK(ia != ib);
    it1 = nd_pso_n64(&t1);
    n_prim = 0;
    CHECK(nd_direct_bind(it1, 0x01020304u, 0u) == 0);
    snap_none = 1; CHECK(nd_direct_bind(ia, 1u, 2u) == 0); snap_none = 0; /* NDR2D: no live snap: the record walks */
    /* a bind: the other mode as the stream sets it (the render mode replaces bits 3 to 31, bits 0 to 2 stay), the combine words, the primitive colour */
    nd_gm.omh = 0; n_filter = 0;
    CHECK(nd_direct_bind(ia, 0xff804020u, 0x55u) == 1);
    CHECK(nd_gm.cw0 == 0xfc000010u && nd_gm.cw1 == 0x11111111u);
    CHECK(nd_gm.prim == 0xff804020u && last_prim == 0xff804020u && nd_gm.plod == 0u && nd_gm.env == 0x55u);
    CHECK(n_leg == 1 && last_leg == 2u && leg_mode == 2 && n_plan == 0 && nd_snap_render_n >= 1);
    CHECK(dual_on == 0);
    n_flush = 0;
    CHECK(nd_direct_bind(ia, 0xff804020u, 0x55u) == 1);
    CHECK(n_flush == 0); /* the same words: no second combine flush (NWS4D) */
    ipl = nd_pso_n64(&pl);
    CHECK(nd_direct_bind(ipl, 1u, 2u) == 1 && n_plan == 1 && plan_active == 1);
    icc = nd_pso_n64(&cc);
    CHECK(nd_direct_bind(icc, 3u, 4u) == 1 && n_const == 1 && last_const == 0xaabbccddu);
    /* the filter bits (12 to 13) ask pm_tex_set_filter when they change */
    {
        NdPsoN64 f = a;
        NdPso i;
        f.omh = 3u << 12; f.omh_m = 3u << 12; f.cw0 = 0xfc000020u;
        i = nd_pso_n64(&f);
        n_filter = 0;
        CHECK(nd_direct_bind(i, 0u, 0u) == 1 && n_filter == 1 && (nd_gm.omh & (3u << 12)) == (3u << 12));
    }
    /* COPY cycle and a G_ZS_PRIM rectangle are not stated */
    nd_gm.omh = 2u << G_MDSFT_CYCLETYPE;
    CHECK(nd_direct_bind(ia, 0u, 0u) == 0);
    nd_gm.omh = 0;
    /* ready: the main colour image only */
    fake_role_set(ROLE_MAIN); nd_tgt.img = NULL;
    CHECK(nd_direct_ready() == 1);
    fake_role_set(ROLE_SLOT);
    CHECK(nd_direct_ready() < 1);
    fake_role_set(ROLE_MAIN); m1.valid = 1;
    CHECK(nd_direct_ready() < 1);
    m1.valid = 0; fake_aux = 3;
    CHECK(nd_direct_ready() < 1);
    fake_aux = -1;
    /* a rectangle: upper left (10, 20), lower right (42, 36), s 0, t 0, 1:1 on a 32 x 16 texture (inclusive lower right pixel is exclusive here) */
    nd_bo.x0 = 0; nd_bo.y0 = 0; nd_bo.fx = nd_bo.fy = 0.f;
    nd_direct_rect((42u * 4u) << 12 | (36u * 4u), (10u * 4u) << 12 | (20u * 4u), 0u, (1024u << 16) | 1024u);
    CHECK(n_rect == 1 && last_rect[0] == 10 && last_rect[1] == 20 && last_rect[2] == 41 && last_rect[3] == 35);
    CHECK(last_st[0] == 0.f && last_st[1] == 0.f && last_st[2] == 1.f && last_st[3] == 1.f);
    n_forget = 0; n_end_clear = 0; gv_epoch = 7;
    nd_direct_end();
    CHECK(n_end_clear == 1 && n_forget == 1 && nd_bo.cur == -1 && gv_epoch == 8);
    /* S5TRECT: nd_trect_run of a 32 x 32 RGBA16 window (uls 0, ult 0, lrs 31, lrt 31): the window arguments are the HUD ones (sh 2, stride = width,
     * the lower right in quarter texels), then the direct rectangle (the same words as the case above) */
    {
        NdTRect t;
        memset(&t, 0, sizeof t);
        CHECK(sizeof(NdTRect) == 104);
        t.img = (const void*)0x1000; t.fmt = G_IM_FMT_RGBA; t.siz = G_IM_SIZ_16b; t.width = 32; t.height = 32;
        t.lrs = 31; t.lrt = 31; t.masks = 5; t.maskt = 5;
        t.w0 = (42u * 4u) << 12 | (36u * 4u); t.w1 = (10u * 4u) << 12 | (20u * 4u); t.hs = 0u; t.hd = (1024u << 16) | 1024u;
        t.cw0 = 0xfc000010u; t.cw1 = 0x11111111u; t.oml = 0x00504340u; t.omh = 0u; t.prim = 0xff00ff00u;
        nd_gm.omh = 0; nd_tgt.img = NULL; fake_role_set(ROLE_MAIN); fake_aux = -1; m1.valid = 0;
        n_win = n_gx = n_walk = 0; n_rect = 0;
        nd_trect_run((const uint32_t*)&t);
        CHECK(n_win == 1 && win_a[0] == 32 && win_a[1] == 0 && win_a[2] == 0 && win_a[3] == 32 && win_a[4] == 32);
        CHECK(win_a[5] == 0 && win_a[6] == 0 && win_a[7] == 124 && win_a[8] == 124);
        CHECK(n_walk == 0 && n_gx == 0 && n_rect == 1 && last_rect[0] == 10 && last_rect[1] == 20 && last_rect[2] == 41 && last_rect[3] == 35);
        /* not ready (a slot role): the same ops go to the walker in a local list */
        fake_role_set(ROLE_SLOT);
        n_win = n_gx = n_walk = 0; n_rect = 0;
        n_alt = 0;
        nd_trect_run((const uint32_t*)&t);
        CHECK(n_win == 1 && n_rect == 0 && n_alt == 1 && n_gx == 0); /* NAT5R: the fallback is the alt range (nd_alt_run) */
        fake_role_set(ROLE_MAIN);
    }
    /* S5CHUDA: nd_direct_quad runs MTX, VTX, TRI, TRI, POP with the words the typed recorder makes of the old ops (low 24 bits of w0, as op_geo passes them) */
    {
        static const float vq[16] = { 0 };
        Gfx g[5];
        NdBindDesc bd;
        const unsigned wr[4] = { 0, 0, 0, 0 };
        gv_epoch = 5; nd_dq_on = 0; q_n = 0; n_gx = 0;
        gSPMatrix(&g[0], 0x1234, G_MTX_PUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        gSPVertex(&g[1], vq, 4, 0);
        gSP1Triangle(&g[2], 0, 1, 2, 0);
        gSP1Triangle(&g[3], 0, 2, 3, 0);
        gSPPopMatrix(&g[4], G_MTX_MODELVIEW);
        CHECK(n_gx == 5);
        nd_direct_quad(0x1234u, vq);
        CHECK(q_n == 5 && gv_epoch == 6 && nd_dq_on == 1);
        CHECK(q_log[0][0] == 1 && q_log[0][1] == (gx_log[0][0] & 0xffffffu) && q_log[0][2] == 0x1234u && q_log[0][3] == 0u && gx_log[0][1] == 0x1234u);
        CHECK(q_log[1][0] == 2 && q_log[1][1] == (gx_log[1][0] & 0xffffffu) && q_log[1][2] == (u32)(uintptr_t)vq && gx_log[1][1] == (u32)(uintptr_t)vq);
        CHECK(q_log[2][0] == 3 && q_log[2][1] == (gx_log[2][0] & 0xffffffu) && q_prep[2] == 0 && q_log[2][3] == ND_FS_TRI1);
        CHECK(q_log[3][0] == 3 && q_log[3][1] == (gx_log[3][0] & 0xffffffu) && q_prep[3] == 0);
        CHECK(q_log[4][0] == 4 && q_log[4][2] == gx_log[4][1]);
        nd_direct_end();
        CHECK(nd_dq_on == 0);
        /* nd_tex_blk_desc is the full window call: origin 0, size w x h, stride w, size (0, 0, (w - 1) << 2, (h - 1) << 2) */
        n_win = 0;
        CHECK(nd_tex_blk_desc(&bd, (const void*)0x2000, G_IM_FMT_IA, G_IM_SIZ_8b, 32, 32, wr, NULL, 0) == 1);
        CHECK(n_win == 1 && win_a[0] == 32 && win_a[1] == 0 && win_a[2] == 0 && win_a[3] == 32 && win_a[4] == 32 && win_a[5] == 0 && win_a[6] == 0 && win_a[7] == 124 && win_a[8] == 124);
        CHECK(nd_tex_blk_desc(&bd, (const void*)0x2000, G_IM_FMT_IA, G_IM_SIZ_8b, 24, 16, wr, NULL, 0) == 1);
        CHECK(n_win == 2 && win_a[0] == 24 && win_a[3] == 24 && win_a[4] == 16 && win_a[7] == 92 && win_a[8] == 60);
        /* S5CHUDB: an IA8 block of 48 x 48 (2304 bytes) and 64 x 64 (4096 bytes) is within the 4 KB byte cap */
        CHECK(nd_tex_blk_desc(&bd, (const void*)0x2000, G_IM_FMT_IA, G_IM_SIZ_8b, 48, 48, wr, NULL, 0) == 1);
        CHECK(nd_tex_blk_desc(&bd, (const void*)0x2000, G_IM_FMT_IA, G_IM_SIZ_8b, 64, 64, wr, NULL, 0) == 1);
        {
            const unsigned wm[4] = { 0, 0, 5, 5 };
            CHECK(nd_tex_blk_desc(&bd, (const void*)0x2000, G_IM_FMT_IA, G_IM_SIZ_8b, 32, 32, wm, NULL, 0) == 0);
            CHECK(nd_tex_blk_desc(&bd, (const void*)0x2000, G_IM_FMT_IA, G_IM_SIZ_8b, 80, 64, wr, NULL, 0) == 0);
        }
    }
    if (fails) return 1;
    printf("nd_direct ok\n");
    return 0;
}
