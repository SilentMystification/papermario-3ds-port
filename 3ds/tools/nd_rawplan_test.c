/* nd_rawplan_test.c: CULL9 task 3 unit. Table of all 32 combinations (decal2, zmark, ok_a, ok_b, ok_z) through raw_batch_plan (nd_rawplan.h).
 * Checks: a batch that needs a template that failed is refused (mask 0) with the matching refuse_why; a drawn batch submits pass B,
 * pass A when decal2 and pass Z when zmark, and never pass B without pass A on a decal2 batch, never a zmark batch without pass Z.
 * Seeded fault (-DRAW_SEED_FAULT): old_plan (the logic before CULL9: a failed pass A or Z was skipped silently) replaces raw_batch_plan;
 * the unit must then print bad. Prints `rawplan ok` or `rawplan bad <n>`. Exit 1 when bad > 0. */
#include <stdio.h>
#include "nd_rawplan.h"

#ifdef RAW_SEED_FAULT
/* the old logic: pass B always submitted, a missing pass A or Z dropped without refusal */
static unsigned old_plan(int decal2, int zmark, int ok_a, int ok_b, int ok_z, unsigned* why) {
    (void)ok_a; (void)ok_z; if (why) *why = 0u;
    if (!ok_b) { if (why) *why = 3u; return 0u; }
    return (decal2 ? RAW_PASS_A : 0u) | RAW_PASS_B | (zmark ? RAW_PASS_Z : 0u);
}
#define PLAN old_plan
#else
#define PLAN raw_batch_plan
#endif

int main(void) {
    int bad = 0, n = 0, drawn = 0, refused = 0;
    for (int decal2 = 0; decal2 < 2; decal2++)
    for (int zmark = 0; zmark < 2; zmark++)
    for (int oka = 0; oka < 2; oka++)
    for (int okb = 0; okb < 2; okb++)
    for (int okz = 0; okz < 2; okz++) {
        unsigned why = 99u;
        const unsigned m = PLAN(decal2, zmark, oka, okb, okz, &why);
        const int need_refuse = (decal2 && !oka) || (zmark && !okz) || !okb;
        n++;
        if (need_refuse) {
            refused++;
            if (m != 0u) { bad++; printf("bad: refused case drawn (d%d z%d a%d b%d Z%d) mask %u\n", decal2, zmark, oka, okb, okz, m); }
            const unsigned want = (decal2 && !oka) ? 1u : (zmark && !okz) ? 2u : 3u;
            if (why != want) { bad++; printf("bad: refuse_why %u want %u (d%d z%d a%d b%d Z%d)\n", why, want, decal2, zmark, oka, okb, okz); }
        } else {
            drawn++;
            const unsigned want = (decal2 ? RAW_PASS_A : 0u) | RAW_PASS_B | (zmark ? RAW_PASS_Z : 0u);
            if (m != want) { bad++; printf("bad: mask %u want %u (d%d z%d a%d b%d Z%d)\n", m, want, decal2, zmark, oka, okb, okz); }
            if ((m & RAW_PASS_B) && decal2 && !(m & RAW_PASS_A)) { bad++; printf("bad: pass B without pass A\n"); }
            if (zmark && !(m & RAW_PASS_Z)) { bad++; printf("bad: zmark pass dropped\n"); }
        }
    }
    if (n != 32 || drawn + refused != 32) bad++;
    if (bad) printf("rawplan bad %d\n", bad);
    else printf("rawplan ok (drawn %d refused %d)\n", drawn, refused);
    return bad != 0;
}
