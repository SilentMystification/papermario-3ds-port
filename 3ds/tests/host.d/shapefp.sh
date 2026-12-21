#!/bin/sh
# HOSTTIER: slow
# SHAPEFP (ASSETS5): the converter output does not depend on the optimisation level. The model is single-precision IEEE per op
# (SSE: -msse2 -mfpmath=sse), no fused multiply-add (-ffp-contract=off), no extended intermediates (-fexcess-precision=standard).
# Two builds with different optimisation (-O0 and -O2) must give byte-equal .nds/.seam/.dlc on sam_11_shape and arn_10_shape.
# ASSETS11: an x87 build (-mfpmath=387, the extended intermediates) must give the same bytes as the SSE build: nd_f32 (nd_f32.h) rounds each float result.
# The PC-vs-ARM proof is the Azahar gate (diff -rq), not this test. Prints "shapefp ok <n> files".
set -e
v=/tmp/shapefp
rm -rf $v; mkdir -p $v/base/assets/us/mapfs/geom $v/o0 $v/o2
for m in sam_11_shape arn_10_shape; do cp /work/assets/us/mapfs/geom/$m.bin $v/base/assets/us/mapfs/geom/; done
FL="-DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
FP="-msse2 -mfpmath=sse -ffp-contract=off -fexcess-precision=standard"
sh 3ds/tools/hostlink.sh -m32 -O0 -Wall -w $FP $FL -DND_SC_VK_BITS=13 -o $v/c0 3ds/tools/nd_shape_conv_main.c 3ds/src/nd_shape_conv.c 3ds/src/nd_seam.c 3ds/src/nd_dlc.c
sh 3ds/tools/hostlink.sh -m32 -O2 -Wall -w $FP $FL -DND_SC_VK_BITS=13 -o $v/c2 3ds/tools/nd_shape_conv_main.c 3ds/src/nd_shape_conv.c 3ds/src/nd_seam.c 3ds/src/nd_dlc.c
sh 3ds/tools/hostlink.sh -m32 -O2 -Wall -w -msse2 -mfpmath=387 -ffp-contract=off -fexcess-precision=standard $FL -DND_SC_VK_BITS=13 -o $v/c387 3ds/tools/nd_shape_conv_main.c 3ds/src/nd_shape_conv.c 3ds/src/nd_seam.c 3ds/src/nd_dlc.c
$v/c0 $v/base $v/o0 bin > $v/c0.txt
$v/c2 $v/base $v/o2 bin > $v/c2.txt
cmp -s $v/c0.txt $v/c2.txt || { echo "shapefp FAIL: the summary lines differ"; exit 1; }
diff -r $v/o0 $v/o2 > $v/diff.txt || { echo "shapefp FAIL: output differs between -O0 and -O2"; head -5 $v/diff.txt; exit 1; }
mkdir -p $v/o387 && $v/c387 $v/base $v/o387 bin > /dev/null
diff -r $v/o2 $v/o387 > $v/diff387.txt || { echo "shapefp FAIL: output differs between SSE and x87"; head -5 $v/diff387.txt; exit 1; }
n=$(ls $v/o2 | wc -l)
[ "$n" -ge 6 ] || { echo "shapefp FAIL: expected 6 output files, got $n"; exit 1; }
echo "shapefp ok $n files"
