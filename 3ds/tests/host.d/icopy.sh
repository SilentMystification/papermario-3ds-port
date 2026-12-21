#!/bin/sh
# HOSTTIER: fast
# IMOV1: pm_interp_copy (Mtx copy with an interp leaf, 3ds/src/pm_interp.c) against the expected lerp of two frames (3ds/tools/pm_interp_copy_test.c).
# Prints `icopy frames 2 bad <b>`. Seeded fault: --fault changes one expected element, bad must be above 0 first.
F="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p build3ds/out
sh 3ds/tools/hostlink.sh $F -o build3ds/out/icopy_bin 3ds/tools/pm_interp_copy_test.c 3ds/src/pm_interp.c || { echo "icopy FAIL build"; exit 1; }
if build3ds/out/icopy_bin --fault > build3ds/out/icopy_fault.txt; then echo "icopy FAIL: the seeded fault passed"; exit 1; fi
grep -q "bad [1-9]" build3ds/out/icopy_fault.txt || { echo "icopy FAIL: fault run gave no bad count"; exit 1; }
echo "icopy seed ok"
build3ds/out/icopy_bin || exit 1
