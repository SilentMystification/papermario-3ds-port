/* KAMEK3: the real Kamek part draw inputs (src/effects/snaking_static.c, D_09001000_3B3D90) through the path of the draw:
 * NdDs -> nd_snap_in (nd_snap_in.c) -> nd_render_state (nd_tmpl.c) -> nd_comb_core (nd_decide.c, the plan out.plan and out.dblend, the input of
 * pm_gpu_plan_key at nd_comb.c:236) -> nd_tmpl_build / nd_tmpl_words (the template of the draw key).
 * The DUMP constants are the register words of draw 115 of build3ds/out/k3_draw115.txt (a KAMEK3 drec run, atest 0x08):
 *   r 104 f 00000861 (alpha test on, G_GREATER, ref 0x08) and r 107 f 00000f61.
 * Checks:
 *  (1) dither + blend: dblend 1 at NdCombIn, NdRender, the plan output (nd_comb_core) and the template key; the template words
 *      register 0x104 and 0x107 equal the DUMP words;
 *  (2) control, the same render mode without G_AC_DITHER: dblend 0 at every stage, the plan equals pm_comb_build (the old plan), no atest;
 *  (3) the seeded fault -DND_SEED_NO_DBLEND (nd_dblend_of returns 0) must fail (1). */
#include <stdio.h>
#include <string.h>
#define _SHIFTL(v, s, w) (((unsigned)(v) & ((1u << (w)) - 1u)) << (s))
#define _SHIFTR(v, s, w) (((unsigned)(v) >> (s)) & ((1u << (w)) - 1u))
#include <PR/gbi.h>
#include "nd.h"
#include "nd_ds.h"
#include "nd_snap.h"
#include "pm_gpu.h"

#define DUMP_R104 0x00000861u /* draw 115, r 104 */
#define DUMP_R107 0x00000f61u /* draw 115, r 107 */

int pm_comb_build(unsigned w0, unsigned w1, int two, int t1only, PmPlan* out);
int nd_tmpl_build(const NdTmplKey* k);
unsigned nd_tmpl_words(int id, const NdTmplWord** out);

/* link stubs: the draw path reads no value of these (template words of the float uniforms are not compared) */
void unpack8(unsigned c, float o[4]) { for (int i = 0; i < 4; i++) o[i] = (float)((c >> (24 - 8 * i)) & 255u) / 255.f; }
uint32_t f32tof24(float v) { (void)v; return 0; }
unsigned char D_800B32E0[0x800], D_800B3AE0[0x800];
unsigned char D_09000000_353BB0[0x400], D_09000400_353FB0[0x400];
unsigned pm_dbg_gen;
int pm_debug_has(const char* w) { (void)w; return 0; }
unsigned pm_ticks(void) { return 0; }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_tex_invalidate(const void* p, unsigned n) { (void)p; (void)n; }
void nd_rec_napi(NdNapiRun run, const void* rec, unsigned units) { (void)run; (void)rec; (void)units; }

static int bad;

/* one draw: the other mode words oh, ol of the render mode, the combine of the draw */
static void draw(const char* name, uint32_t oh, uint32_t ol, uint32_t w0, uint32_t w1, int want_dblend) {
    NdDs ds;
    NdCombIn in;
    NdRender r;
    NdCombOut out;
    NdTmplKey k;
    const NdTmplWord* tw = NULL;
    unsigned nw, i;
    uint32_t v104 = 0xffffffffu, v107 = 0xffffffffu;
    PmPlan plain;
    memset(&ds, 0, sizeof ds);
    ds.w.omode_h = oh; ds.w.omode_l = ol;
    ds.w.comb_w0 = w0; ds.w.comb_w1 = w1;
    ds.w.prim = 0x80402010u; ds.w.envc = 0x00ff7f3fu; ds.w.prim_lod = 0x40u;
    ds.w.tex_on = 1; ds.comb_set = 1;
    nd_snap_in(&ds, 0, 0, &in);
    nd_render_state(oh, ol, 0, &r);
    nd_comb_core(&in, 0u, 0, &out);
    memset(&k, 0, sizeof k);
    k.atest_on = r.atest >= 0; k.aref = (uint8_t)(r.atest >= 0 ? r.atest : 0);
    k.z = 1; /* a 3D draw with depth on: the depth enable bit of R_DEPTH_COLOR_MASK (den) */
    k.zcmp = r.zcmp; k.zupd = r.zupd; k.r_blend = r.blend; k.nocol = r.nocol; k.decal = r.decal;
    k.combine = 8; k.two = 1; k.t1only = 0; k.w0 = w0; k.w1 = w1; k.dblend = (uint8_t)in.dblend;
    if (nd_tmpl_build(&k) >= 0) {
        nw = nd_tmpl_words(nd_tmpl_build(&k), &tw);
        for (i = 0; tw && i < nw; i++) { if (tw[i].reg == 0x104) v104 = tw[i].val; if (tw[i].reg == 0x107) v107 = tw[i].val; }
    }
    printf("%s: dblend in %d render %d out %d key %d | use %d plan_on %d | atest %d r104 %08x r107 %08x\n", name, in.dblend, r.dblend, out.dblend,
           k.dblend, out.use, out.plan_on, r.atest, v104, v107);
    if (in.dblend != want_dblend || r.dblend != want_dblend || out.dblend != want_dblend || k.dblend != want_dblend) { printf("FAIL %s: dblend is not %d at every stage\n", name, want_dblend); bad++; }
    if (want_dblend) {
        if (v104 != DUMP_R104) { printf("FAIL %s: r104 %08x, dump %08x\n", name, v104, DUMP_R104); bad++; }
        if (v107 != DUMP_R107) { printf("FAIL %s: r107 %08x, dump %08x\n", name, v107, DUMP_R107); bad++; }
        if (!out.use || !out.plan_on) { printf("FAIL %s: plan not used\n", name); bad++; }
    } else {
        /* the old plan: pm_comb_build with dblend 0 */
        if (pm_comb_build(w0, w1, 1, 0, &plain) != 0) { printf("FAIL %s: plain build\n", name); bad++; }
        if (out.plan_on && memcmp(&out.plan, &plain, sizeof plain) != 0) { printf("FAIL %s: plan differs from the old plan\n", name); bad++; }
        if (r.atest >= 0) { printf("FAIL %s: atest on without dither\n", name); bad++; }
    }
}

int main(void) {
    /* the Kamek combine (snaking_static D_09001000: gsDPSetCombineLERP(TEXEL0, 0, TEXEL0, 0, 0, 0, 0, TEXEL0, ENVIRONMENT, PRIMITIVE, COMBINED, PRIMITIVE, COMBINED, 0, PRIMITIVE, 0)) */
    Gfx k = gsDPSetCombineLERP(TEXEL0, 0, TEXEL0, 0, 0, 0, 0, TEXEL0, ENVIRONMENT, PRIMITIVE, COMBINED, PRIMITIVE, COMBINED, 0, PRIMITIVE, 0);
    const uint32_t oh = G_CYC_2CYCLE;                                  /* gsDPSetCycleType(G_CYC_2CYCLE) */
    const uint32_t dith = G_AC_DITHER | G_RM_PASS | G_RM_ZB_CLD_SURF2;  /* gsDPSetRenderMode(G_RM_PASS, G_RM_ZB_CLD_SURF2) + gsDPSetAlphaCompare(G_AC_DITHER) */
    const uint32_t plainl = G_AC_NONE | G_RM_PASS | G_RM_ZB_CLD_SURF2; /* the same render mode, no dither */
    draw("kamek dither", oh, dith, k.words.w0, k.words.w1, 1);
    draw("kamek no dither", oh, plainl, k.words.w0, k.words.w1, 0);
    printf("nd_kamek3 bad %d\n", bad);
    return bad ? 1 : 0;
}
