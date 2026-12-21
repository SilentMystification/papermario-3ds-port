#!/bin/sh
# HOSTTIER: fast
# INTERP9: nd_amap (nd_amap.h) and the anchor flag of a fill word (nd_nr.h). Seeded fault -DAMAP_FAULT must fail.
F="-Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p build3ds/out
sh 3ds/tools/hostlink.sh $F -o build3ds/out/interp9_bin 3ds/tools/nd_amap_test.c -lm || { echo "interp9 FAIL build"; exit 1; }
sh 3ds/tools/hostlink.sh $F -DAMAP_FAULT -o build3ds/out/interp9_fault 3ds/tools/nd_amap_test.c -lm || { echo "interp9 FAIL build fault"; exit 1; }
if build3ds/out/interp9_fault > build3ds/out/interp9_fault.txt; then echo "interp9 FAIL: the seeded fault passed"; exit 1; fi
build3ds/out/interp9_bin || exit 1
