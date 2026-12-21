#!/bin/sh
# HOSTTIER: fast
# INTERP2: the vertex pair table of 3ds/src/pm_interp.c (3ds/tools/pm_interp_vtx_test.c).
# Seeded fault: --fault expects cur instead of the lerp, bad must be above 0.
F="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p build3ds/out
sh 3ds/tools/hostlink.sh $F -o build3ds/out/interp2_bin 3ds/tools/pm_interp_vtx_test.c 3ds/src/pm_interp.c || { echo "interp2 FAIL build"; exit 1; }
if build3ds/out/interp2_bin --fault > build3ds/out/interp2_fault.txt; then echo "interp2 FAIL: the seeded fault passed"; exit 1; fi
grep -q "bad [1-9]" build3ds/out/interp2_fault.txt || { echo "interp2 FAIL: fault run gave no bad count"; exit 1; }
sh 3ds/tools/hostlink.sh $F -DVSLOT_FAULT -o build3ds/out/interp2_vf 3ds/tools/pm_interp_vtx_test.c 3ds/src/pm_interp.c || { echo "interp2 FAIL build vslot fault"; exit 1; }
if build3ds/out/interp2_vf > build3ds/out/interp2_vf.txt; then echo "interp2 FAIL: the walker fault passed"; exit 1; fi
grep -q "bad [1-9]" build3ds/out/interp2_vf.txt || { echo "interp2 FAIL: walker fault run gave no bad count"; exit 1; }
echo "interp2 seed ok"
build3ds/out/interp2_bin || exit 1
