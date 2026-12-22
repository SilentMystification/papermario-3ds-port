/* nd_st_test.c: host test of the state calls (nd_st.h) against the macros they replace (STUNIT). Each shape records the macro form under the
 * redirect of nd_gbi.h (A) and the setter form (B) in a custom gfx range. The two must agree on (1) the stream words from the mark to the
 * NDC_END word, (2) the unit log of nd_stream_run(mark), (3) the nd_r11_state result (return, cw, has_cb, nmo, mo). Prints "stunit ok 18/18",
 * or "stunit FAIL <name>" for the first shape that differs, and exits 1. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "ultra64.h"
#include "variables.h"
#include "pm_port.h"
#include "gbi_custom.h"
#include "nd.h"
#include "nd_api.h"
#include "nd_gtab.h"
#include "nd_cmd.h"
#include "nd_gbi.h"
#include "nd_st.h"
#include "nd_ds.h" /* NAT4A: the test state of run_one */
_Static_assert(ND_SOM_H == G_SETOTHERMODE_H, "ND_SOM_H");

/* the redirect target of the macro form: gMainGfxPos is the top-level packet pointer (nd_gbi.h D9) */
Gfx* gMainGfxPos;
s32 gCurrentDisplayContextIndex;
const NdNDev* const nd_rm_dev[0x3d]; /* nd_rmtab.c: the render mode lists, all NULL here */
int is_host(u32 p) { (void)p; return 0; }
char __end__[1];
u8 gMapShapeData[1];
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }
void pm_log_evt(const char* fmt, ...) { (void)fmt; }
void pm_fatal_stop(const char* msg) { (void)msg; }
int pm_debug_has(const char* name) { (void)name; return 0; } /* the switches are off in the host test (nd_model.c PM5) */
unsigned pm_dbg_gen;
int pm_interp_repl;
const float (*pm_interp_find(const void* m))[4] { (void)m; return 0; }
uint32_t f32tof24(float f) { (void)f; return 0; } /* nd_tmpl.c: libctru, not used here */
void nd_walk_rec_model(const Gfx* q) { (void)q; }
void nd_walk_spr(const Gfx* q) { (void)q; }
void nd_walk_ent(const Gfx* q, unsigned words) { (void)q; (void)words; }
void nd_texrect_run(const uint32_t* p) { (void)p; }
void nd_parts_run(const uint32_t* rec) { (void)rec; }
void nd_parts_run_v(const uint32_t* rec) { (void)rec; }
const NdGTab* nd_gtab_find(const void* list) { (void)list; return 0; }
uint32_t nd_mkey_a(const uint32_t* rec) { (void)rec; return 0; }

/* the walker side: nd_stream_run hands each state run to nd_walk_state; the double logs each unit (word pair) */
static uint32_t ulog[512]; static unsigned nulog;
void nd_nr_run(const uint32_t* q) { const unsigned n = (q[-2] >> 16) & 0xffu;
    for (unsigned i = 0; i < n && nulog < 256u; i++) { ulog[2u * nulog] = q[2u * i]; ulog[2u * nulog + 1u] = q[2u * i + 1u]; nulog++; }
}
#include "nd_rec_log.h" /* NAT6G1 */

/* nd_model.c defines nd_r11_state (MDL-5f); nd_recs.c reads it */
int nd_r11_state(uint32_t addr, const uint32_t** nr, uint32_t* cw, int* has_cb, uint32_t* mo, unsigned* nmo);

/* the macro form (A) and the setter form (B) of each shape: the fixtures are the root call sites (draw_img_util.c:21, :26, :27) */
static void m_rm(void) { gDPSetRenderMode(gMainGfxPos++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2); }
static void n_rm(void) { nd_pso_rm(G_RM_TEX_EDGE, G_RM_TEX_EDGE2); }
static void n6a(void) { nd_ds.sc_lost = 0; nd_ds.sc_dirty = 0; gDPSetEnvColor(gMainGfxPos++, 11, 22, 33, 44); gDPSetPrimColor(gMainGfxPos++, 0, 0, 55, 66, 77, 88); (void)nd_rec_mark(); gDPSetEnvColor(gMainGfxPos++, 11, 22, 33, 44); gDPSetPrimColor(gMainGfxPos++, 0, 0, 55, 66, 77, 88); } /* NAT6A: nd_rec_mark resets the shadow, so the second pair is unmarked */
static void m_cyc(void) { gDPSetCycleType(gMainGfxPos++, G_CYC_1CYCLE); }
static void n_cyc(void) { nd_pso_cyc(G_CYC_1CYCLE); }
static void m_filt(void) { gDPSetTextureFilter(gMainGfxPos++, G_TF_BILERP); }
static void n_filt(void) { nd_pso_filt(G_TF_BILERP); }
static void m_persp(void) { gDPSetTexturePersp(gMainGfxPos++, G_TP_PERSP); }
static void n_persp(void) { nd_pso_persp(G_TP_PERSP); }
static void m_lut(void) { gDPSetTextureLUT(gMainGfxPos++, G_TT_RGBA16); }
static void n_lut(void) { nd_pso_lut(G_TT_RGBA16); }
static void m_dither(void) { gDPSetColorDither(gMainGfxPos++, G_CD_DISABLE); }
static void n_dither(void) { nd_pso_dither(G_CD_DISABLE); }
static void m_alcmp(void) { gDPSetAlphaCompare(gMainGfxPos++, G_AC_THRESHOLD); }
static void n_alcmp(void) { nd_pso_alcmp(G_AC_THRESHOLD); }
static void m_aldith(void) { gDPSetAlphaDither(gMainGfxPos++, G_AD_NOISE); }
static void n_aldith(void) { nd_pso_aldith(G_AD_NOISE); }
static void m_lod(void) { gDPSetTextureLOD(gMainGfxPos++, G_TL_TILE); }
static void n_lod(void) { nd_pso_lod(G_TL_TILE); }
static void m_detail(void) { gDPSetTextureDetail(gMainGfxPos++, G_TD_CLAMP); }
static void n_detail(void) { nd_pso_detail(G_TD_CLAMP); }
static void m_conv(void) { gDPSetTextureConvert(gMainGfxPos++, G_TC_FILT); }
static void n_conv(void) { nd_pso_conv(G_TC_FILT); }
static void m_combkey(void) { gDPSetCombineKey(gMainGfxPos++, G_CK_NONE); }
static void n_combkey(void) { nd_pso_combkey(G_CK_NONE); }
static void m_cc(void) { gDPSetCombineMode(gMainGfxPos++, G_CC_DECALRGBA, G_CC_DECALRGBA); }
static void n_cc(void) { nd_pso_cc(G_CC_DECALRGBA, G_CC_DECALRGBA); }
static void m_som(void) { gSPSetOtherMode(gMainGfxPos++, G_SETOTHERMODE_L, G_MDSFT_RENDERMODE, 29, 0x00100000); }
static void n_som(void) { nd_pso_som(G_SETOTHERMODE_L, G_MDSFT_RENDERMODE, 29, 0x00100000); }
static void m_geom_set(void) { gSPSetGeometryMode(gMainGfxPos++, G_ZBUFFER); }
static void n_geom_set(void) { nd_pso_geom_set(G_ZBUFFER); }
static void m_geom_clr(void) { gSPClearGeometryMode(gMainGfxPos++, G_SHADE); }
static void n_geom_clr(void) { nd_pso_geom_clr(G_SHADE); }
static void m_tex(void) { gSPTexture(gMainGfxPos++, 0x8000, 0x8000, 0, G_TX_RENDERTILE, G_ON); }
static void n_tex(void) { nd_tex_on(0x8000, 0x8000, 0, G_TX_RENDERTILE, G_ON); }
static void m_scis(void) { gDPSetScissor(gMainGfxPos++, G_SC_NON_INTERLACE, 10.0F, 20.0F, 300.0F, 200.0F); }
static void n_scis(void) { nd_pso_scis(G_SC_NON_INTERLACE, 10.0F, 20.0F, 300.0F, 200.0F); }
/* GFXPOS7: a stored typed unit (draw_box.c:462) through the redirect and through nd_pso_unit: a combine unit and the no-op unit */
static const uint32_t unit_cc[2] = ND_CMB_W(G_CC_DECALRGBA, G_CC_DECALRGBA);
static const uint32_t unit_nop[2] = ND_CMB_NOP;
static void m_unit(void) { nd_gx_w(gMainGfxPos++, unit_cc[0], unit_cc[1]); }
static void n_unit(void) { nd_pso_unit(unit_cc[0], unit_cc[1]); }
static void m_unop(void) { nd_gx_w(gMainGfxPos++, unit_nop[0], unit_nop[1]); }
static void n_unop(void) { nd_pso_unit(unit_nop[0], unit_nop[1]); }

/* one run of a shape: the words of the range, its unit log, and the r11 result */
typedef struct {
    uint32_t w[256]; unsigned nw;
    uint32_t u[512]; unsigned nu;
    int r; uint32_t cw[2]; int hcb; uint32_t mo[8]; unsigned nmo;
    NdDs ds; /* NAT4K: core 1 state after the shape (a dropped unit still changes it) */
} Res;

static void run_one(void (*fn)(void), Res* out) {
    memset(out, 0, sizeof *out);
    { static NdDs d0; static int have; if (!have) { d0 = nd_ds; have = 1; } nd_ds = d0; } /* NAT4A: each run starts from the same core 1 state */
    gMainGfxPos = nd_rec_task();
    const uint32_t* mk = nd_rec_mark();
    fn();
    nd_rec_end();
    memcpy(&out->ds, &nd_ds, sizeof nd_ds); /* NAT4K */
    const uint32_t* en = nd_rec_pos();
    out->nw = (unsigned)(en - mk);
    if (out->nw > 256u) out->nw = 256u;
    memcpy(out->w, mk, out->nw * sizeof(uint32_t));
    nulog = 0;
    nd_stream_run(mk);
    out->nu = nulog * 2u;
    memcpy(out->u, ulog, out->nu * sizeof(uint32_t));
    const uint32_t* nr = 0;
    out->r = nd_r11_state((uint32_t)(uintptr_t)mk, &nr, out->cw, &out->hcb, out->mo, &out->nmo);
}

static int same(const Res* a, const Res* b) {
    return a->nw == b->nw && memcmp(a->w, b->w, a->nw * sizeof(uint32_t)) == 0
        && a->nu == b->nu && memcmp(a->u, b->u, a->nu * sizeof(uint32_t)) == 0
        && a->r == b->r && memcmp(a->cw, b->cw, sizeof a->cw) == 0 && a->hcb == b->hcb
        && a->nmo == b->nmo && memcmp(a->mo, b->mo, sizeof a->mo) == 0 && memcmp(&a->ds, &b->ds, sizeof a->ds) == 0; /* NAT4K */
}

typedef struct { const char* name; void (*mac)(void); void (*nat)(void); } Shape;
static const Shape shapes[] = {
    { "rm", m_rm, n_rm }, { "cyc", m_cyc, n_cyc }, { "filt", m_filt, n_filt }, { "persp", m_persp, n_persp },
    { "lut", m_lut, n_lut }, { "dither", m_dither, n_dither }, { "alcmp", m_alcmp, n_alcmp }, { "aldith", m_aldith, n_aldith },
    { "lod", m_lod, n_lod }, { "detail", m_detail, n_detail }, { "conv", m_conv, n_conv }, { "combkey", m_combkey, n_combkey },
    { "cc", m_cc, n_cc }, { "som", m_som, n_som }, { "geom_set", m_geom_set, n_geom_set }, { "geom_clr", m_geom_clr, n_geom_clr },
    { "tex", m_tex, n_tex }, { "scis", m_scis, n_scis }, { "unit", m_unit, n_unit }, { "unop", m_unop, n_unop },
};

/* RUINS2: custom gfx ranges (nd_rec_cgfx, model.c nd_cgfx_one) whose ops change the state, so each one is marked. The model draw must
 * still follow the list: a refusal (why 3) means the model is not drawn at all (the isk_01 light haze, HazePreGfx). */
static void c_haze(void) { nd_rec_cgfx(1); gDPSetAlphaDither(gMainGfxPos++, G_AD_NOISE); nd_rec_cgfx(0); }
static void c_tint(void) { nd_rec_cgfx(1); gDPSetRenderMode(gMainGfxPos++, G_RM_TEX_EDGE, G_RM_TEX_EDGE2); gDPSetEnvColor(gMainGfxPos++, 1, 2, 3, 4);
    gDPSetPrimColor(gMainGfxPos++, 0, 0, 5, 6, 7, 8); gDPSetCombineMode(gMainGfxPos++, G_CC_DECALRGBA, G_CC_DECALRGBA); nd_rec_cgfx(0); }
static void c_tex(void) { nd_rec_cgfx(1); gSPTexture(gMainGfxPos++, 0x8000, 0x8000, 0, G_TX_RENDERTILE, G_ON); nd_rec_cgfx(0); }
/* DRAWFIX: a vertex copy that a pre builder draws takes the state of the model record, not the state at the build (the whale body, the
 * Club 64 sign). The model record names one draw range; its entry record holds the model's geometry and render mode. */
static const uint32_t* rng_find(const uint32_t* p, const void* run) { /* the first NAPI record of run in the range at p */
    for (unsigned i = 0; p && i < 256u; i++) {
        const uint32_t h = p[0];
        if (h >> 24 == NDC_END) break;
        if (h >> 24 == NDC_JUMP) { p = (const uint32_t*)(uintptr_t)p[1]; continue; }
        if (h >> 24 == NDC_NAPI && p[1] == (uint32_t)(uintptr_t)run) return p;
        p += 2u + 2u * ((h >> 16) & 0xffu);
    }
    return 0;
}
static int vcopy_test(void) {
    static const uint32_t list[2] = { ND_FS_W0(ND_FS_END, 0), 0 };
    static uint32_t bind[6] = { ND_FS_W0(ND_FS_GEOM, 0), G_ZBUFFER | G_CULL_BACK, ND_FS_W0(ND_FS_OML, ND_FS_A_RENDERMODE), 0x00552078u, ND_FS_W0(ND_FS_END, 0), 0 };
    static const NdNDev dev = { .list = list, .u = list, .nu = 0, .ntri = 20 };
    static uint32_t rec[2 * G_PM_REC_WORDS];
    gMainGfxPos = nd_rec_task();
    const uint32_t* pre = nd_rec_mark();
    nd_rec_cgfx(1); nd_rec_vcopy(&dev); nd_rec_cgfx(0);
    nd_rec_end();
    nd_ds.w.geom = G_FOG; nd_ds.w.omode_l = 0u; /* the state at the build, not the model's */
    rec[0] = (uint32_t)G_PM_REC << 24; rec[1] = (uint32_t)(uintptr_t)bind; rec[22] = (uint32_t)(uintptr_t)pre;
    for (int k = 0; k < 2; k++) { /* two models may run one range: each gets its own draw range */
        const uint32_t* p = nd_rec_mark();
        nd_rec_model(rec, G_PM_REC_WORDS);
        if (p[0] >> 24 != NDC_MODEL || !p[2 + 27]) return 1;
        const uint32_t* r = (const uint32_t*)(uintptr_t)p[2 + 27];
        const uint32_t* ew = rng_find(r, (const void*)nd_ew_run);
        const uint32_t* dr = rng_find(r, (const void*)nd_ndev_rec);
        NdNDev d;
        if (!ew || !dr || ew[2] != (G_ZBUFFER | G_CULL_BACK) || (ew[4] & ~7u) != 0x00552078u) return 2;
        nd_ndev_unpack(&d, dr + 2);
        if (d.u != list || d.ntri != 0) return 3;
    }
    if (rng_find(pre, (const void*)nd_ndev_rec)) return 4; /* the shared range holds no draw */
    return 0;
}
void nd_sci_run(const uint32_t* r);
void nd_omh_run(const uint32_t* r); /* NAT4J */
void nd_epm_run(const uint32_t* r); /* NAT6C */
int main(void) {
    static Res a, b;
    unsigned n = (unsigned)(sizeof shapes / sizeof shapes[0]), ok = 0;
    for (unsigned i = 0; i < n; i++) {
        run_one(shapes[i].mac, &a);
        run_one(shapes[i].nat, &b);
        if (!same(&a, &b)) { printf("stunit FAIL %s\n", shapes[i].name); return 1; }
        ok++;
    }
    run_one(n_rm, &b); /* NAT4K: the mark only; a marked OML is not recorded */
    if (b.nw < 4u || b.w[1] != (uint32_t)(uintptr_t)nd_epm_run || b.w[2] != 0u || b.nu != 0u) { printf("stunit FAIL run\n"); return 1; } /* NAT6C: the mark is an nd_epm_run record (the header word is not tested: the nat seed changes it) */
    run_one(n_scis, &b); if (b.nw < 4u || b.w[0] != NDC_HDR(NDC_NAPI, 1, 1) || b.w[1] != (uint32_t)(uintptr_t)nd_sci_run || b.w[2] != (10u | 20u << 16) || b.w[3] != (300u | 200u << 16) || b.nu != 0u) { printf("stunit FAIL nat\n"); return 1; } /* NAT4I */
    run_one(n_cyc, &b); if (b.nw < 4u || b.w[0] != NDC_HDR(NDC_NAPI, 1, 1) || b.w[1] != (uint32_t)(uintptr_t)nd_omh_run || b.w[2] != (0xC0000000u | G_MDSFT_CYCLETYPE | 2u << 8) || b.w[3] != G_CYC_1CYCLE || b.nu != 0u) { printf("stunit FAIL nat\n"); return 1; } /* NAT4J */
    run_one(n6a, &b); /* NAT6A: the second pair is unmarked: one nd_prim_run record, no ENV or PRIM unit */
    { unsigned pr = 0, bad = 0; for (unsigned i = 0; i + 1 < b.nw; i++) if (b.w[i] == NDC_HDR(NDC_NAPI, 1, 1) && b.w[i + 1] == (uint32_t)(uintptr_t)nd_prim_run) pr++;
      for (unsigned j = 0; j < b.nu; j++) if (b.u[j] >> 24 == ND_FS_ENV || b.u[j] >> 24 == ND_FS_PRIM) bad++;
      if (pr != 1u || bad != 0) { printf("stunit FAIL nat6a\n"); return 1; } } /* NAT6A */
    run_one(c_haze, &b);
    if (b.r != 1 || b.nmo != 1u || b.mo[0] != ND_FS_W0(ND_FS_OMH, G_MDSFT_ALPHADITHER | 2u << 8) || b.mo[1] != G_AD_NOISE) { printf("stunit FAIL cgfx haze r %d nmo %u\n", b.r, b.nmo); return 1; }
    run_one(c_tint, &b);
    if (b.r != 1 || b.nmo != 1u || b.mo[0] >> 24 != ND_FS_OML || !b.hcb) { printf("stunit FAIL cgfx tint r %d nmo %u hcb %d\n", b.r, b.nmo, b.hcb); return 1; }
    run_one(c_tex, &b);
    if (b.r != 0) { printf("stunit FAIL cgfx tex\n"); return 1; } /* an op the model draw cannot follow stays refused */
    { const int v = vcopy_test(); if (v) { printf("stunit FAIL vcopy %d\n", v); return 1; } } /* DRAWFIX */
    printf("stunit ok %u/%u\n", ok, n);
    return 0;
}
