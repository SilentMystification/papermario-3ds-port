/* KAMEK2: the dither + blend combine plan (pm_comb.c, pm_comb_build_dv) against the plain plan.
 * Kamek part combine (src/effects/snaking_static.c, D_09001000_3B3D90): cycle 1 alpha = TEXEL0 alone, so with dblend the alpha group is TEXEL0 * TEXEL0.
 * Checks: (1) dblend 0 equals pm_comb_build for every word; (2) dblend 1 changes only the alpha group of the Kamek word;
 * (3) dblend 1 changes nothing for a word whose cycle 1 alpha is not TEXEL0 alone (MSG_FX_DITHER_FADE-type words stay byte equal).
 * Seeded fault: -DCOMB_NO_DBLEND (the override off) must fail check (2). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#define _SHIFTL(v, s, w) (((unsigned)(v) & ((1u << (w)) - 1u)) << (s))
#define _SHIFTR(v, s, w) (((unsigned)(v) >> (s)) & ((1u << (w)) - 1u))
#include <PR/gbi.h>
#include "pm_gpu.h"

int pm_comb_build_dv(unsigned w0, unsigned w1, int two, int t1only, int vprim, int dblend, PmPlan* out);

static int same_colour(const PmPlan* a, const PmPlan* b) {
    if (a->n != b->n) return 0;
    for (int i = 0; i < a->n; i++)
        if (memcmp(&a->st[i].g[0], &b->st[i].g[0], sizeof a->st[i].g[0]) != 0) return 0;
    return 1;
}
static int same_alpha(const PmPlan* a, const PmPlan* b) {
    if (a->n != b->n) return 0;
    for (int i = 0; i < a->n; i++)
        if (memcmp(&a->st[i].g[1], &b->st[i].g[1], sizeof a->st[i].g[1]) != 0) return 0;
    return 1;
}
static int same_plan(const PmPlan* a, const PmPlan* b) { return same_colour(a, b) && same_alpha(a, b); }

static int bad;

static void check_word(const char* name, unsigned w0, unsigned w1, int expect_change) {
    PmPlan p0, p1, pold;
    int r0 = pm_comb_build_dv(w0, w1, 1, 0, 0, 0, &p0);
    int r1 = pm_comb_build_dv(w0, w1, 1, 0, 0, 1, &p1);
    int ro = pm_comb_build(w0, w1, 1, 0, &pold);
    if (r0 != ro || r0 != 0 || r1 != 0) { printf("%s: build rc %d %d %d\n", name, r0, r1, ro); bad++; return; }
    if (!same_plan(&p0, &pold)) { printf("%s: dblend 0 differs from pm_comb_build\n", name); bad++; }
    if (getenv("KAMEK2_DUMP")) { for (int i = 0; i < p0.n; i++) printf("%s st%d a0 %u %u %u f%u | a1 %u %u %u f%u\n", name, i, p0.st[i].g[1].src[0], p0.st[i].g[1].src[1], p0.st[i].g[1].src[2], p0.st[i].g[1].func, p1.st[i].g[1].src[0], p1.st[i].g[1].src[1], p1.st[i].g[1].src[2], p1.st[i].g[1].func); }
    if (expect_change) {
        if (!same_colour(&p0, &p1)) { printf("%s: colour group changed\n", name); bad++; }
        if (same_alpha(&p0, &p1)) { printf("%s: alpha group unchanged (expected TEXEL0 * TEXEL0)\n", name); bad++; }
    } else {
        if (!same_plan(&p0, &p1)) { printf("%s: dblend 1 changed a word that must stay\n", name); bad++; }
    }
    printf("%s: colour %s alpha %s\n", name, same_colour(&p0, &p1) ? "same" : "changed", same_alpha(&p0, &p1) ? "same" : "changed");
}

int main(void) {
    Gfx k = gsDPSetCombineLERP(TEXEL0, 0, TEXEL0, 0, 0, 0, 0, TEXEL0, ENVIRONMENT, PRIMITIVE, COMBINED, PRIMITIVE, COMBINED, 0, PRIMITIVE, 0);
    Gfx t = gsDPSetCombineLERP(TEXEL0, 0, TEXEL0, 0, TEXEL0, 0, TEXEL0, 0, ENVIRONMENT, PRIMITIVE, COMBINED, PRIMITIVE, COMBINED, 0, PRIMITIVE, 0);
    Gfx m = gsDPSetCombineLERP(0, 0, 0, SHADE, 0, 0, 0, ENVIRONMENT, TEXEL0, 0, PRIMITIVE, 0, TEXEL0, 0, PRIMITIVE, 0);
    check_word("kamek", k.words.w0, k.words.w1, 1);
    check_word("cycle1 alpha not texel0 alone", t.words.w0, t.words.w1, 0);
    check_word("shade word", m.words.w0, m.words.w1, 0);
    printf("nd_kamek2 bad %d\n", bad);
    return bad ? 1 : 0;
}
