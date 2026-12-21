#!/bin/sh
# HOSTTIER: fast
# KAMEK2: the dither + blend combine plan (pm_comb_build_dv, 3ds/tools/nd_kamek2_test.c). Seeded fault: pm_comb.c without the KAMEK2 override must fail.
set -e
F="-w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -ffunction-sections -fdata-sections -Wl,--gc-sections -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
S="3ds/tools/nd_kamek2_test.c 3ds/src/pm_comb.c"
gcc $F -o /tmp/ndkamek2 $S -lm
gcc $F -DCOMB_NO_DBLEND -o /tmp/ndkamek2_f $S -lm
if /tmp/ndkamek2_f > /dev/null; then echo "kamek2 seeded fault not seen"; exit 1; fi
/tmp/ndkamek2
