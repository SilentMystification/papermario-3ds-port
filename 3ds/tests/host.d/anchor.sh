#!/bin/sh
# INTERP3: nd_anchor_dxy (nd_mtx.c) on hand-set L and K translates. Seeded fault -DANCHOR_FAULT (returns the L translate) must fail the repl 0 case.
N=/tmp/anchor; rm -rf $N; mkdir -p $N
cat > $N/t.c <<'EOT'
#include <stdio.h>
#include "nd.h"
const float (*pm_interp_find(const void* m))[4] { (void)m; return 0; }
int pm_interp_repl;
int main(void) {
    int dx, dy, bad = 0;
    nd_mv_sp = 0;
    nd_mv[0][3][0] = 10.5f; nd_mv[0][3][1] = 20.f; nd_mv_k[0][3][0] = 10.f; nd_mv_k[0][3][1] = 20.f;
    nd_anchor_dxy(0, &dx, &dy); if (dx != 0 || dy != 0) { printf("anchor FAIL repl0 %d %d\n", dx, dy); bad = 1; }
    nd_anchor_dxy(1, &dx, &dy); if (dx != 2 || dy != 0) { printf("anchor FAIL repl1 %d %d\n", dx, dy); bad = 1; }
    nd_mv_k[0][3][0] = 10.5f;
    nd_anchor_dxy(1, &dx, &dy); if (dx != 0 || dy != 0) { printf("anchor FAIL same %d %d\n", dx, dy); bad = 1; }
    if (!bad) printf("anchor ok 3\n");
    return bad;
}
EOT
F="-m32 -Wall -Wextra -Werror -I 3ds/include -msse2 -mfpmath=sse -ffp-contract=off"
gcc $F -DANCHOR_FAULT -o $N/seed $N/t.c 3ds/src/nd_mtx.c -lm || { echo "anchor FAIL seed build"; exit 1; }
$N/seed | grep -q "FAIL repl0" || { echo "anchor seeded fault not seen"; exit 1; }
gcc $F -o $N/t $N/t.c 3ds/src/nd_mtx.c -lm || { echo "anchor FAIL build"; exit 1; }
$N/t
