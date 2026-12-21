#!/bin/sh
# HOSTTIER: fast
# KAMEK3: the real Kamek part draw inputs through nd_snap_in, nd_render_state, nd_comb_core and nd_tmpl_build (3ds/tools/nd_kamek3_test.c). The register words of the draw equal the dump of draw 115 (build3ds/out/k3_draw115.txt). Seeded fault: nd_dblend_of returns 0 (ND_SEED_NO_DBLEND) must fail.
set -e
F="-m32 -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -w -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
S="3ds/tools/nd_kamek3_test.c 3ds/src/nd_snap_in.c 3ds/src/nd_decide.c 3ds/src/nd_psokey.c 3ds/src/nd_tmpl.c 3ds/src/pm_comb.c"
gcc $F -o /tmp/ndkamek3 $S -lm
gcc $F -DND_SEED_NO_DBLEND -o /tmp/ndkamek3_f $S -lm
if /tmp/ndkamek3_f > /dev/null; then echo "kamek3 seeded fault not seen"; exit 1; fi
/tmp/ndkamek3
