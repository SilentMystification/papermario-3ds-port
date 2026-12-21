#!/bin/sh
# HOSTTIER: fast
# FLKRX: the leaf pairs of pm_interp.c need the same occurrence count of (node, site) in both steps (3ds/tools/pm_interp_cnt_test.c).
F="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p build3ds/out
sh 3ds/tools/hostlink.sh $F -o build3ds/out/interp_cnt_bin 3ds/tools/pm_interp_cnt_test.c 3ds/src/pm_interp.c || { echo "interp_cnt FAIL build"; exit 1; }
build3ds/out/interp_cnt_bin || exit 1
