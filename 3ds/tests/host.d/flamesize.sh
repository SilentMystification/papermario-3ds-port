#!/bin/sh
# HOSTTIER: fast
sh 3ds/tools/game_local.sh need 3ds/tests/flame/n64_isk03.bin || exit 0  # GAMELOCAL: skipped (not run) when the local game file is missing
# FLAMESIZE: the flame mask against N64 RAM and the PM_CC_36 / PM_CC_37 plan (3ds/tools/nd_flame_test.c). Seeded fault: pm_comb.c without the COMBINED order must fail.
set -e
F="-m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -ffunction-sections -fdata-sections -Wl,--gc-sections -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
S="3ds/tools/nd_flame_test.c 3ds/src/nd_decide.c 3ds/src/nd_psokey.c 3ds/src/nd_tmpl.c 3ds/src/pm_comb.c 3ds/src/nd_flame.c"
gcc $F -o /tmp/ndflame $S -lm
gcc $F -DCOMB_NO_CMBLERP -o /tmp/ndflame_f $S -lm
if /tmp/ndflame_f > /dev/null; then echo "flamesize seeded fault not seen"; exit 1; fi
/tmp/ndflame
