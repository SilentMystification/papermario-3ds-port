/* FLAMESIZE: the combiner plans of the flame mask passes (src/effects/flame.c, list D_090009E0_354590) against the RDP formula.
 * Shape pass: gsDPSetCombineMode(PM_CC_36, PM_CC_37). The RDP reads TEXEL1 of cycle 2 from tile 0, so the alpha is
 * (COMBINED - TEXEL0) * TEXEL0 + TEXEL0. The draw must take the general plan (not the legacy TEXEL0 * SHADE mode, which drops the
 * noise and squares the shape: the flame came out about half as large). Cycle 1 alpha is 1 or more and clamps to 1, as the PICA does. */
#include <stdio.h>
#include <string.h>
#include "nd.h"
#include "nd_api.h"

void unpack8(unsigned c, float o[4]) { for (int i = 0; i < 4; i++) o[i] = (float)((c >> (24 - 8 * i)) & 255u) / 255.f; }

static float cl(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }
static float ab(float v) { return v < 0.f ? -v : v; }

int main(void) {
    const unsigned w0 = 0xfc10e5ffu, w1 = 0x2f091c12u;
    NdCombIn c;
    NdCombOut o;
    unsigned* t = c.tst;
    int bad = 0;
    memset(&c, 0, sizeof c);
    t[0] = (w0 >> 20) & 0xf; t[2] = (w0 >> 15) & 0x1f; t[1] = (w1 >> 28) & 0xf; t[3] = (w1 >> 15) & 7;
    t[4] = (w0 >> 12) & 7;   t[6] = (w0 >> 9) & 7;     t[5] = (w1 >> 12) & 7;   t[7] = (w1 >> 9) & 7;
    t[8] = (w0 >> 5) & 0xf;  t[10] = w0 & 0x1f;        t[9] = (w1 >> 24) & 0xf; t[11] = (w1 >> 6) & 7;
    t[12] = (w1 >> 21) & 7;  t[14] = (w1 >> 18) & 7;   t[13] = (w1 >> 3) & 7;   t[15] = w1 & 7;
    c.w0 = w0; c.w1 = w1; c.omode_h = 1u << 20; /* G_CYC_2CYCLE */
    c.leg_mode = 2; c.tex_on = 1; c.t1_valid = 1; c.comb_set = 1;
    nd_comb_core(&c, 0, 0, &o);
    if (!o.plan_on || !o.plan.uses_tex1) { printf("flame FAIL: the shape pass has no plan that reads TEXEL1 (leg %d)\n", o.leg); return 1; }
    pm_comb_colours(&o.plan, 0, 0, 0, 0, 0);
    for (int i = 0; i <= 255; i++) {
        for (int j = 0; j <= 255; j += 5) {
            const float a = (float)i / 255.f, b = (float)j / 255.f, sh[4] = { 1.f, 1.f, 1.f, 1.f };
            const float t0[4] = { a, a, a, a }, t1[4] = { b, b, b, b };
            float out[4];
            pm_comb_eval(&o.plan, t0, t1, sh, out);
            if (ab(out[0] - cl((a - b) * a + b)) > 1.f / 128.f || ab(out[3] - cl((1.f - a) * a + a)) > 1.f / 128.f) bad++;
        }
    }
    printf("flame shape pass: bad %d\n", bad);
    return bad != 0;
}
