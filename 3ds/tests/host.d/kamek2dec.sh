#!/bin/sh
# HOSTTIER: slow
# KAMEK2 group 2: the decision with dblend (3ds/tools/nd_kamek2_dec_test.c). Seeded faults: plan override off, and dc_eval without a*a, must fail.
set -e
F="-m32 -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -w -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
S="3ds/tools/nd_kamek2_dec_test.c 3ds/src/nd_decide.c 3ds/src/nd_psokey.c 3ds/src/nd_tmpl.c 3ds/src/pm_comb.c"
gcc $F -o /tmp/ndkamek2dec $S -lm
gcc $F -DCOMB_NO_DBLEND -o /tmp/ndkamek2dec_f1 $S -lm
gcc $F -DDC_NO_SQUARE -o /tmp/ndkamek2dec_f2 $S -lm
if /tmp/ndkamek2dec_f1 > /dev/null; then echo "kamek2dec seeded fault 1 not seen"; exit 1; fi
if /tmp/ndkamek2dec_f2 > /dev/null; then echo "kamek2dec seeded fault 2 not seen"; exit 1; fi
/tmp/ndkamek2dec
