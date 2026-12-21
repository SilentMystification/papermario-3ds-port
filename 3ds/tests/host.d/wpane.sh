#!/bin/sh
# HOSTTIER: fast
# WINDOWS5: the pane DLC segment (sn 0, ls 0) takes the render state of its walker list: other mode 50503230 (model.c appendGfx_roomwin_pane),
# not the last snap 00504f50 (drec 229:3 probe: the snap held the room state). Seed -DWP_SEED: the segment takes the snap word, so the test must fail.
T=/tmp
F0="-DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
gcc -m32 -w $F0 -c -o $T/wpane_comb.o 3ds/src/pm_comb.c || exit 1
cat > $T/wpane_t.c <<'EOT'
#include <stdio.h>
#include <string.h>
#include "nd.h"
#include "nd_int.h"
int main(void) {
    NdRender pane, snap; int bad = 0;
#ifdef WP_SEED
    const uint32_t oml = 0x00504f50u; /* the seeded fault: the snap word */
#else
    const uint32_t oml = 0x50503230u; /* the list's walker state */
#endif
    memset(&pane, 0, sizeof pane); memset(&snap, 0, sizeof snap);
    nd_render_state(0, oml, 0, &pane);
    nd_render_state(0, 0x00504f50u, 0, &snap);
    if (pane.nocol != 1 || pane.zupd != 1) bad++;
    if (snap.nocol != 0 || snap.zupd != 0) bad++;
    if (bad) { printf("wpane FAIL %d\n", bad); return 1; }
    printf("wpane ok\n"); return 0;
}
EOT
sed -n '/^uint32_t f32tof24/,/^}/p' 3ds/tools/nd_dual_test.c >> $T/wpane_t.c # the host copy of libctru f32tof24 (nd_tmpl.c calls it)
F="-m32 -Wall -Wextra -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
sh 3ds/tools/hostlink.sh $F -Werror -o $T/wpane $T/wpane_t.c 3ds/src/nd_tmpl.c $T/wpane_comb.o -lm || exit 1
$T/wpane || exit 1
sh 3ds/tools/hostlink.sh $F -DWP_SEED -o $T/wpane_seed $T/wpane_t.c 3ds/src/nd_tmpl.c $T/wpane_comb.o -lm
if $T/wpane_seed > /dev/null; then echo "wpane FAIL: the seeded fault passed"; exit 1; fi; echo "wpane seed ok"
