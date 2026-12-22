#!/bin/sh
# HOSTTIER: fast
# CULL6: a culled object of a site (one step less) never gets another object's previous matrix (3ds/tools/pm_interp_cull_test.c).
F="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p build3ds/out
sh 3ds/tools/hostlink.sh $F -o build3ds/out/interp_cull_bin 3ds/tools/pm_interp_cull_test.c 3ds/src/pm_interp.c || { echo "interp_cull FAIL build"; exit 1; }
build3ds/out/interp_cull_bin || exit 1
