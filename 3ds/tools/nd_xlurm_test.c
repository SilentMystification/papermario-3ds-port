/* nd_xlurm_test.c: CULL7 XLU render state. The device entry ndd_Gfx_RM1_SURFACE_XLU (RENDER_MODE_IDX_08, the mode of the flo_24 water squares
 * o219, o220: RENDER_MODE_SURFACE_XLU_LAYER1) is Gfx_RM1_SURFACE_XLU (3ds/tools/gfxin/src/model.c): gsDPSetRenderMode(G_RM_AA_ZB_XLU_SURF,
 * G_RM_AA_ZB_XLU_SURF2), cycle 1, G_CULL_BOTH cleared (no face cull). The words are the GBI macros (include/PR/gbi.h), not the port's values.
 * nd_render_state (nd_tmpl.c) must read: depth test on (Z_CMP), depth write off (no Z_UPD), blend on (CLR_IN * A_IN + CLR_MEM * (1 - A)),
 * no alpha test, no colour write off, no decal. The control OPA surface must read depth write on and blend off. */
#include <stdio.h>
#include <string.h>
#define _SHIFTL(v, s, w) (((unsigned)(v) & ((1u << (w)) - 1u)) << (s))
#define _SHIFTR(v, s, w) (((unsigned)(v) >> (s)) & ((1u << (w)) - 1u))
#include <PR/gbi.h>
#include "nd.h"
#include "nd_ds.h"
#include "nd_snap.h"
#include "pm_gpu.h"

void nd_render_state(uint32_t omode_h, uint32_t m, int depth_img, NdRender* o);
/* the same stubs as nd_kamek3_test.c (the colour unpack and the depth float format are not used by the render state) */
void unpack8(unsigned c, float o[4]) { for (int i = 0; i < 4; i++) o[i] = (float)((c >> (24 - 8 * i)) & 255u) / 255.f; }
uint32_t f32tof24(float v) { (void)v; return 0; }

static int bad;
static void expect(const char* what, int got, int want) {
    if (got != want) { bad++; printf("FAIL %s: got %d want %d\n", what, got, want); }
}

int main(void) {
    NdRender r;
    /* G_CYC_1CYCLE: cycle type 0 in the H word */
    const uint32_t oh = 0u;
    const uint32_t xlu = (uint32_t)(G_RM_AA_ZB_XLU_SURF | G_RM_AA_ZB_XLU_SURF2);
    nd_render_state(oh, xlu, 0, &r);
    expect("xlu zcmp (Z_CMP on)", r.zcmp, 1);
    expect("xlu zupd (no Z_UPD)", r.zupd, 0);
    expect("xlu blend (FORCE_BL, CLR_IN*A_IN + CLR_MEM*(1-A))", r.blend, 1);
    expect("xlu atest off", r.atest, -1);
    expect("xlu nocol off", r.nocol, 0);
    expect("xlu decal off", r.decal, 0);
    const uint32_t opa = (uint32_t)(G_RM_AA_ZB_OPA_SURF | G_RM_AA_ZB_OPA_SURF2);
    nd_render_state(oh, opa, 0, &r);
    expect("opa zcmp", r.zcmp, 1);
    expect("opa zupd", r.zupd, 1);
    expect("opa blend off", r.blend, 0);
    if (bad) { printf("xlurm FAIL %d\n", bad); return 1; }
    printf("xlurm OK\n");
    return 0;
}
