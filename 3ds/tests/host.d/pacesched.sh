#!/bin/sh
# HOSTTIER: fast
# PACESCHED: pm_pace.h (R2d) gives the step count of every PAL speed combo over 600 panel vblanks without drift, and gap 2 for 60/30 (the US schedule).
T=$(mktemp -d) || exit 1
cat > $T/t.c <<'CEOF'
#include <stdio.h>
#include "pm_pace.h"
static int check(unsigned panel, unsigned step, unsigned n_vb, unsigned want_steps) {
    PmPace p; unsigned vb = 0, steps = 0, gaps_ok = 1;
    pm_pace_init(&p, panel, step);
    unsigned due = 0; /* first step is due at vblank 0 */
    while (vb < n_vb) { /* each step at vblank due; gap to the next */
        if (due >= n_vb) break;
        unsigned g = pm_pace_gap(&p);
        if (g != (unsigned)(((unsigned long long)(steps + 1) * panel) / step) - (unsigned)(((unsigned long long)steps * panel) / step)) gaps_ok = 0;
        due += g; steps++; vb = due;
    }
    printf("pace %u/%u over %u vblanks: steps %u (want %u) gaps %s\n", panel, step, n_vb, steps, want_steps, gaps_ok ? "exact" : "BAD");
    return steps == want_steps && gaps_ok;
}
int main(void) {
    int ok = 1;
    ok &= check(60, 30, 600, 300);  /* US: 2 vblanks per step */
    ok &= check(60, 25, 600, 250);  /* PAL logic 25 on the 60 Hz panel counter: gaps of 2 and 3, mean 2.4 */
    ok &= check(60, 50, 600, 500);  /* PAL display 50 cadence on the 60 Hz counter */
    ok &= check(60, 60, 600, 600);
    ok &= check(50, 25, 600, 300);  /* a 50 Hz counter: 2 vblanks per step, 600 vblanks = 12 s */
    ok &= check(50, 30, 600, 360);
    /* the US gap is exactly 2 on every step */
    PmPace p; pm_pace_init(&p, 60, 30); for (int i = 0; i < 1000; i++) if (pm_pace_gap(&p) != 2) { printf("pace US gap not 2 at step %d\n", i); ok = 0; break; }
    printf(ok ? "pacesched ok\n" : "pacesched FAIL\n");
    return ok ? 0 : 1;
}
CEOF
sh 3ds/tools/hostlink.sh -Wall -Wextra -I 3ds/include -o $T/t $T/t.c || { echo "pacesched FAIL: compile"; exit 1; }
$T/t || { echo "pacesched FAIL"; exit 1; }
rm -rf "$T"
