#!/bin/sh
# HOSTTIER: fast
# INTERP3: nd_anchor_dxy (nd_mtx.c) on hand-set L and K translates. Seeded fault -DANCHOR_FAULT (returns the L translate) must fail the repl 0 case.
N=/tmp/anchor; rm -rf $N; mkdir -p $N
cat > $N/t.c <<'EOT'
#include <stdio.h>
#include "nd.h"
#include "pm_anchor_nest.h"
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
    /* shift: x -4 (0xffc) + 8 = 4, y 5 - 6 wraps to -1 (0xfff), the tile byte stays */
    { uint32_t w = nd_anchor_shift(0x03000000u | (0xffcu << 12) | 5u, 8, -6); if (w != (0x03000000u | (4u << 12) | 0xfffu)) { printf("anchor FAIL shift %08x\n", w); bad = 1; } }
    /* nesting: only the outermost begin and end act */
    { int n = 0, o1 = pm_anchor_nest_begin(&n), o2 = pm_anchor_nest_begin(&n), e1 = pm_anchor_nest_end(&n), e2 = pm_anchor_nest_end(&n), e3 = pm_anchor_nest_end(&n);
      if (!(o1 == 1 && o2 == 0 && e1 == 0 && e2 == 1 && e3 == 0 && n == 0)) { printf("anchor FAIL nest %d%d%d%d%d\n", o1, o2, e1, e2, e3); bad = 1; } }
    if (!bad) printf("anchor ok 5\n");
    return bad;
}
EOT
F="-m32 -Wall -Wextra -Werror -I 3ds/include -I include -msse2 -mfpmath=sse -ffp-contract=off"
sh 3ds/tools/hostlink.sh $F -DANCHOR_FAULT -o $N/seed $N/t.c 3ds/src/nd_mtx.c -lm || { echo "anchor FAIL seed build"; exit 1; }
$N/seed | grep -q "FAIL repl0" || { echo "anchor seeded fault not seen"; exit 1; }
sh 3ds/tools/hostlink.sh $F -o $N/t $N/t.c 3ds/src/nd_mtx.c -lm || { echo "anchor FAIL build"; exit 1; }
$N/t
