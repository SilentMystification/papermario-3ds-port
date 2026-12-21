#!/bin/sh
# HOSTTIER: fast
# INTERP10: the texture scroll shift of 3ds/src/pm_interp.c (3ds/tools/pm_interp_scroll_test.c).
# Seeded fault: -DSCROLL_FAULT takes the long way round the wrap, the test must fail.
F="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p build3ds/out
sh 3ds/tools/hostlink.sh $F -o build3ds/out/interp10_bin 3ds/tools/pm_interp_scroll_test.c 3ds/src/pm_interp.c || { echo "interp10 FAIL build"; exit 1; }
build3ds/out/interp10_bin > build3ds/out/interp10.txt || { echo "interp10 FAIL: the scroll shift is wrong"; cat build3ds/out/interp10.txt; exit 1; }
sh 3ds/tools/hostlink.sh $F -DSCROLL_FAULT -o build3ds/out/interp10_f 3ds/tools/pm_interp_scroll_test.c 3ds/src/pm_interp.c || { echo "interp10 FAIL build fault"; exit 1; }
if build3ds/out/interp10_f > build3ds/out/interp10_fault.txt; then echo "interp10 FAIL: the seeded fault passed"; exit 1; fi
grep -q "bad [1-9]" build3ds/out/interp10_fault.txt || { echo "interp10 FAIL: fault run gave no bad count"; exit 1; }
echo "interp10 seed ok"
