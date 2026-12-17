/* nd_stateleak_test.c: STATELEAK host test. A draw reads no state of an earlier unrelated draw.
 * A: a model draw with a leg 4 combine gives the same NdDraw and key for two walker cconst values (nd_model.c).
 * B: the model snap keeps the dual_on of its own record (nd_msnap.c, nd_msnap_in.c).
 * C: the sky restores the fog, blend, prim and env it changed (src/background.c, the STATELEAK-SV and STATELEAK-RS lines).
 * The script (3ds/tests/host.d/stateleak.sh) adds D (the text of the walker model call in pm_gpu.c).
 * Prints `stateleak abc ok` and exit 0, or FAIL lines and exit 1. */
#include <stdio.h>
#include <string.h>
#include "nd_op.h"
#include "nd.h"
#include "nd_ops.h"
#include "nd_ds.h"
#include "nd_msnap.h"
#include "nd_nr.h"
#include "PR/mbi.h"
#include "PR/gbi.h"
int pm_debug_has(const char* name) { (void)name; return 0; }
int pm_interp_repl;
const float (*pm_interp_find(const void* m))[4] { (void)m; return 0; }
uint32_t f32tof24(float f) { (void)f; return 0; }
int nd_cw_t1only(uint32_t w0, uint32_t w1) { (void)w0; (void)w1; return 0; } /* test stub: the TEXEL1 rename is not read here */

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL %s\n", msg); fails++; } } while (0)

static void oth(unsigned* p, unsigned op, unsigned sft, unsigned len, unsigned v) {
    unsigned field = 32u - sft - len;
    p[0] = (op << 24) | (field << 8) | (len - 1u);
    p[1] = v;
}
static void typ(unsigned* L, unsigned n) {
    for (unsigned i = 0; i < n; i++) {
        uint32_t t[2];
        if ((L[2 * i] >> 24) == OP_ENDDL) { L[2 * i] = ND_FS_W0(ND_FS_END, 0); L[2 * i + 1] = 0; continue; }
        nd_op_xlate(L[2 * i], L[2 * i + 1], t);
        L[2 * i] = t[0]; L[2 * i + 1] = t[1];
    }
}

/* A: the same record and context, two walker cconst values (the two draw orders) */
static void part_a(void) {
    unsigned L4[3][2];
    NdMode mode;
    NdUnit u0 = { 0x00200020u, 0x2206u, 0u, 0x0304b340u, 0x3u, 0u };
    NdGvP gv;
    NdMCtx c;
    NdDraw d1, d2;
    NdMState s1, s2;
    Gfx cg;
    unsigned rec[28];
    float db = 0.001f;
    int r1, r2;
    oth(L4[0], OP_SETOTHERMODE_H, 20, 2, 0u);
    oth(L4[1], OP_SETOTHERMODE_L, 0, 32, 0x00FF1C33u | 0x10000000u);
    L4[2][0] = OP_ENDDL << 24; L4[2][1] = 0;
    typ(&L4[0][0], 3);
    CHECK(nd_mode_compile(&mode, &L4[0][0]) == 1, "A: 1CYC mode compiles");
    gDPSetCombineMode(&cg, G_CC_PRIMITIVE, G_CC_PRIMITIVE);
    memset(rec, 0, sizeof rec);
    memset(&gv, 0, sizeof gv);
    gv.uvso[0] = 0.5f; gv.uvso[1] = 0.25f; gv.uvso[2] = -1.f; gv.uvso[3] = 2.f;
    gv.cm[3] = 1.f; gv.ca[3] = 1.f; gv.zm[0] = 1.f;
    memset(&c, 0, sizeof c);
    c.mode = &mode; c.u0 = &u0; c.gv = &gv; c.has_comb = 1; c.comb_w0 = cg.words.w0; c.comb_w1 = cg.words.w1;
    c.geom_base = 1; c.wind = 1; c.draw_3d = 1; c.dview = 1; c.rgb_scale = 1; c.r_mix = 0; c.r_memblend = 0; c.r_replace = 0;
    c.prim = 0xffffffffu; c.mixcol = 0;
    c.known_h = 0x00FFFFFFu; c.known_l = 0xFFFFFFFFu; c.base_oh = 0; c.base_ol = 0;
    memcpy(&c.dbias, &db, 4);
    c.cconst = 0x11111111u;
    memset(&d1, 0, sizeof d1); memset(&s1, 0, sizeof s1);
    r1 = nd_model_state(rec, &c, &d1, &s1);
    c.cconst = 0xEEEEEEEEu;
    memset(&d2, 0, sizeof d2); memset(&s2, 0, sizeof s2);
    r2 = nd_model_state(rec, &c, &d2, &s2);
    CHECK(r1 == 1 && r2 == 1, "A: leg 4 record draws natively");
    printf("stateleak A combine %d why %d\n", s1.k.combine, s1.why); fflush(stdout);
    CHECK(s1.k.combine == 4, "A: the record is leg 4");
    CHECK(memcmp(&d1, &d2, sizeof d1) == 0, "A: NdDraw does not depend on the walker cconst");
    CHECK(memcmp(&s1.k, &s2.k, sizeof s1.k) == 0, "A: key does not depend on the walker cconst");
}

/* B: the model snap carries the dual_on of its own record (nd_msnap_gvc reads d_dual; the text of nd_msnap.c is checked by the script) */
static void part_b(void) {
    NdDs ds;
    NdMSnap m;
    memset(&ds, 0, sizeof ds);
    ds.dual_on = 1;
    nd_msnap_take(&ds, &m);
    CHECK(m.d_dual == 1, "B: d_dual 1 for dual_on 1");
    ds.dual_on = 0;
    nd_msnap_take(&ds, &m);
    CHECK(m.d_dual == 0, "B: d_dual 0 for dual_on 0");
}

/* C: the sky state of nd_ds after the sky is the state before it */
#undef nd_nr
#define nd_nr(k, v) nd_ds_apply(&nd_ds, (k), (v))
void nd_sky_ds_get(uint32_t o[5]);
static void part_c(void) {
    const uint32_t pre_f = ND_NR_RGBA(10, 20, 30, 40), pre_b = ND_NR_RGBA(11, 21, 31, 41);
    const uint32_t pre_p = ND_NR_RGBA(50, 60, 70, 80), pre_e = ND_NR_RGBA(90, 100, 110, 120);
    const uint32_t lod_pre = 0x0102u;
    unsigned step;
    for (step = 0; step < 6; step++) {
        const int bg_mix = step < 3 ? 1 : 0, bg_remap = step < 3 ? 0 : 1;
        const unsigned a = (step % 3) == 0 ? 0u : (step % 3) == 1 ? 128u : 255u;
        NdMSnap m;
        int bgMix = bg_mix, bgRemap = bg_remap;
        memset(&nd_ds, 0, sizeof nd_ds);
        printf("stateleak C step %u pre\n", step); fflush(stdout);
        nd_ds_apply(&nd_ds, ND_FS_W0(ND_FS_FOG, 0u), pre_f);
        nd_ds_apply(&nd_ds, ND_FS_W0(ND_FS_BLEND, 0u), pre_b);
        nd_ds_apply(&nd_ds, ND_FS_W0(ND_FS_PRIM, lod_pre), pre_p);
        nd_ds_apply(&nd_ds, ND_FS_W0(ND_FS_ENV, 0u), pre_e);
        printf("stateleak C step %u sky\n", step); fflush(stdout);
        {
#include "sv.inc"
            if (bgMix) { nd_nr(ND_FS_W0(ND_FS_FOG, 0u), ND_NR_RGBA(a, a, a, 255u)); nd_nr(ND_FS_W0(ND_FS_BLEND, 0u), ND_NR_RGBA(a, a, a, 255u)); }
            if (bgRemap) { nd_nr(ND_FS_W0(ND_FS_PRIM, 0u), ND_NR_RGBA(0, 0, a, 255u)); nd_nr(ND_FS_W0(ND_FS_ENV, 0u), ND_NR_RGBA(a, 0, 0, 255u)); }
#include "rs.inc"
        }
        printf("stateleak C step %u take\n", step); fflush(stdout);
        nd_msnap_take(&nd_ds, &m);
        CHECK(m.fogc == pre_f, "C: fog colour restored after the sky");
        CHECK(m.blendc == pre_b, "C: blend colour restored after the sky");
        CHECK(m.prim == pre_p && m.prim_lod == lod_pre, "C: prim restored after the sky");
        CHECK(m.envc == pre_e, "C: env restored after the sky");
    }
}

int main(void) {
    printf("stateleak part A\n"); fflush(stdout);
    part_a();
    printf("stateleak part B\n"); fflush(stdout);
    part_b();
    printf("stateleak part C\n"); fflush(stdout);
    part_c();
    if (fails) return 1;
    printf("stateleak abc ok\n");
    return 0;
}
