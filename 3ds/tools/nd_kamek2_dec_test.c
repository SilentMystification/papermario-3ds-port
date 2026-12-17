/* KAMEK2 group 2: the decision (nd_comb_core, dc_eval, dc_new) with dblend. Table of recorded combine words:
 * kamek: the Kamek part combine (cycle 1 alpha TEXEL0 alone, src/effects/snaking_static.c, D_09001000_3B3D90, blend and G_AC_DITHER).
 * msgdither: the MSG_FX_DITHER_FADE text combine PM_CC_02 on both cycles (src/msg_draw.c, nd_pso_cc(PM_CC_02, PM_CC_02) with the dither compare).
 * Checks:
 *  (1) kamek with dblend 1: the plan is used (out.use 1) and the plan alpha is a*a, as dc_eval;
 *  (2) msgdither: the plan and the decision are equal for dblend 0 and 1 (the cycle 1 alpha is not TEXEL0 alone);
 *  (3) the dblend 0 output of both words is printed so an old and a new build can be diffed (old: no dblend field).
 * Seeded faults: -DCOMB_NO_DBLEND (plan override off) and -DDC_NO_SQUARE (dc_eval without a*a) must fail check (1). */
#include <stdio.h>
#include <string.h>
#define _SHIFTL(v, s, w) (((unsigned)(v) & ((1u << (w)) - 1u)) << (s))
#define _SHIFTR(v, s, w) (((unsigned)(v) >> (s)) & ((1u << (w)) - 1u))
#include <PR/gbi.h>
#include "nd.h"
#include "pm_gpu.h"

/* link stubs: the decision reads no values of these (the template words of f32tof24 are not compared) */
void unpack8(unsigned c, float o[4]) { for (int i = 0; i < 4; i++) o[i] = (float)((c >> (24 - 8 * i)) & 255u) / 255.f; }
uint32_t f32tof24(float v) { (void)v; return 0; }
unsigned char D_800B32E0[0x800], D_800B3AE0[0x800];
unsigned char D_09000000_353BB0[0x400], D_09000400_353FB0[0x400];
unsigned pm_dbg_gen;
int pm_debug_has(const char* w) { (void)w; return 0; }
unsigned pm_ticks(void) { return 0; }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_tex_invalidate(const void* p, unsigned n) { (void)p; (void)n; }
void nd_rec_napi(int run, const void* rec, unsigned units) { (void)run; (void)rec; (void)units; }

static int bad;

static void run(const char* name, unsigned w0, unsigned w1, int dblend, NdCombOut* o) {
    NdCombIn in;
    memset(&in, 0, sizeof in);
    in.w0 = w0; in.w1 = w1;
    in.omode_h = (1u << 20);      /* G_CYC_2CYCLE */
    in.prim = 0x80402010u; in.env = 0x00ff7f3fu; in.prim_lo8 = 0x40;
    in.comb_set = 1; in.tex_on = 1; in.use_t1 = 0; in.t1_valid = 1; /* tile 1 loaded: the table words may read TEXEL1 */
    in.dblend = dblend;
    nd_comb_core(&in, 0u, 0, o);
    printf("%s dblend %d: use %d why %d plan_on %d n %d alpha0 %u %u %u f%u\n", name, dblend, o->use, o->why, o->plan_on, o->plan.n,
           o->plan.st[0].g[1].src[0], o->plan.st[0].g[1].src[1], o->plan.st[0].g[1].src[2], o->plan.st[0].g[1].func);
}

extern float nd_dec_ep_dblend;
int main(void) {
    Gfx k = gsDPSetCombineLERP(TEXEL0, 0, TEXEL0, 0, 0, 0, 0, TEXEL0, ENVIRONMENT, PRIMITIVE, COMBINED, PRIMITIVE, COMBINED, 0, PRIMITIVE, 0);
    Gfx m = gsDPSetCombineLERP(0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0, 0, 0, 0, TEXEL0, TEXEL0, 0, PRIMITIVE, 0);
    NdCombOut k0, k1, m0, m1;
    run("kamek", k.words.w0, k.words.w1, 0, &k0);
    run("kamek", k.words.w0, k.words.w1, 1, &k1);
    run("msgdither", m.words.w0, m.words.w1, 0, &m0);
    run("msgdither", m.words.w0, m.words.w1, 1, &m1);
    /* (1) the dither + blend Kamek plan is used, differs from the plain one, and equals dc_eval (plan error ep ~ 0) */
    if (nd_dec_ep_dblend > 1e-3f) { printf("FAIL: plan error with dblend %g (dc_eval and the plan disagree)\n", (double)nd_dec_ep_dblend); bad++; }
    if (!k1.use || !k1.plan_on) { printf("FAIL: kamek dblend 1 plan not used\n"); bad++; }
    if (k0.use == k1.use && memcmp(&k0.plan, &k1.plan, sizeof k0.plan) == 0) { printf("FAIL: kamek dblend 1 plan equals the plain plan\n"); bad++; }
    /* (2) the MSG word is unchanged by dblend (plan and decision) */
    if (m0.use != m1.use || m0.plan_on != m1.plan_on || memcmp(&m0.plan, &m1.plan, sizeof m0.plan) != 0) { printf("FAIL: msgdither changed by dblend\n"); bad++; }
    printf("nd_kamek2 dec bad %d\n", bad);
    return bad ? 1 : 0;
}
