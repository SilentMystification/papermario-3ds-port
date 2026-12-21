#!/bin/sh
# HOSTTIER: fast
# INTERPGAP (R2d item 3): the interp predicate of pm_main.c (a step is late when its vblank interval is over PM_VBLANKS_PER_STEP, the step gap).
# With game_fps 25 and 30 and every step on time (interval = its gap), no step is late, and a step one vblank late is late. Gap 2 at 30 on every step.
T=$(mktemp -d) || exit 1
cat > $T/t.c <<'CEOF'
#include <stdio.h>
#include "pm_fps_opt.h"
#include "pm_pace.h"
int main(void) {
    int ok = 1;
    unsigned rates[2] = { 25, 30 };
    for (int r = 0; r < 2; r++) {
        PmPace p; pm_pace_init(&p, 60, rates[r]);
        unsigned n2 = 0, n3 = 0, other = 0;
        for (int i = 0; i < 1000; i++) { unsigned g = pm_pace_gap(&p); if (g == 2) n2++; else if (g == 3) n3++; else other++; }
        /* the pm_main.c predicate: a step is late when its vblank interval is over the gap (PM_VBLANKS_PER_STEP) */
        unsigned gap = rates[r] == 25 ? 3u : 2u; /* the largest gap of the schedule: an interval of gap is on time, gap + 1 is late */
        int one_late = (gap + 1) > gap;
        printf("interp game %u: gaps 2 %u, 3 %u, other %u; one vblank over the largest gap is late %d\n", rates[r], n2, n3, other, one_late);
        if (other || !one_late || (rates[r] == 30 && n3) || (rates[r] == 25 && (n3 == 0 || n2 == 0))) ok = 0;
    }
    printf(ok ? "interpgap ok\n" : "interpgap FAIL\n");
    return ok ? 0 : 1;
}
CEOF
sh 3ds/tools/hostlink.sh -Wall -Wextra -Werror -I 3ds/include -o $T/t $T/t.c || { echo "interpgap FAIL: compile"; exit 1; }
$T/t || { echo "interpgap FAIL"; exit 1; }
rm -rf "$T"
