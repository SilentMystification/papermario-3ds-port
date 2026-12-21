#!/bin/sh
# HOSTTIER: fast
# INTERP8: the leaf key of 3ds/src/pm_interp.c (3ds/tools/pm_interp_key_test.c): (node, call site, occurrence), no node gate.
# Seeded fault: -DINTERP8_FAULT builds the old (node, idx) key with the node gate; the run must fail.
F="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p build3ds/out
sh 3ds/tools/hostlink.sh $F -DINTERP8_FAULT -o build3ds/out/interp8_fault_bin 3ds/tools/pm_interp_key_test.c 3ds/src/pm_interp.c || { echo "interp8 FAIL build fault"; exit 1; }
if build3ds/out/interp8_fault_bin > build3ds/out/interp8_fault.txt; then echo "interp8 FAIL: the seeded fault passed"; exit 1; fi
grep -q "interp8 bad [1-9]" build3ds/out/interp8_fault.txt || { echo "interp8 FAIL: fault run gave no bad count"; exit 1; }
echo "interp8 seed ok"
sh 3ds/tools/hostlink.sh $F -o build3ds/out/interp8_bin 3ds/tools/pm_interp_key_test.c 3ds/src/pm_interp.c || { echo "interp8 FAIL build"; exit 1; }
build3ds/out/interp8_bin || exit 1
