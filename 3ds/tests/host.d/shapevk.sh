#!/bin/sh
# HOSTTIER: slow
# SHAPEVK (ASSETS S5/S8): the converter output is byte-equal at VK_BITS 17 and 13 on the largest map (sam_11_shape, 196224 B .nds).
# VK_BITS is the vertex dedup table size (3ds/src/nd_shape_conv.c, ND_SC_VK_BITS). The matches are exact, so the table size must not change
# any byte. Prints "shapevk ok <n> files". Seeded fault: one byte of the 13 output changed must differ.
set -e
v=/tmp/shapevk
rm -rf $v; mkdir -p $v/base/assets/us/mapfs/geom $v/o17 $v/o13
cp /work/assets/us/mapfs/geom/sam_11_shape.bin $v/base/assets/us/mapfs/geom/
FL="-DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
FP="-msse2 -mfpmath=sse -ffp-contract=off -fexcess-precision=standard"
sh 3ds/tools/hostlink.sh -m32 -O2 -Wall $FP $FL -DND_SC_VK_BITS=17 -o $v/c17 3ds/tools/nd_shape_conv_main.c 3ds/src/nd_shape_conv.c 3ds/src/nd_seam.c 3ds/src/nd_dlc.c
sh 3ds/tools/hostlink.sh -m32 -O2 -Wall $FP $FL -DND_SC_VK_BITS=13 -o $v/c13 3ds/tools/nd_shape_conv_main.c 3ds/src/nd_shape_conv.c 3ds/src/nd_seam.c 3ds/src/nd_dlc.c
$v/c17 $v/base $v/o17 bin > $v/c17.txt
$v/c13 $v/base $v/o13 bin > $v/c13.txt
cmp -s $v/c17.txt $v/c13.txt || { echo "shapevk FAIL: the summary lines differ"; exit 1; }
diff -r $v/o17 $v/o13 > $v/diff.txt || { echo "shapevk FAIL: output differs at VK_BITS 17 and 13"; head -5 $v/diff.txt; exit 1; }
n=$(ls $v/o13 | wc -l)
[ "$n" -ge 1 ] || { echo "shapevk FAIL: no output files"; exit 1; }
# seeded fault: one byte of the 13 output changed must be seen
cp -r $v/o13 $v/seed13
printf '\377' | dd of=$v/seed13/sam_11_shape.pk bs=1 seek=$(( $(wc -c < $v/seed13/sam_11_shape.pk) - 1 )) conv=notrunc 2>/dev/null
if diff -r $v/o17 $v/seed13 > /dev/null; then echo "shapevk seed FAIL: the changed byte was not detected"; exit 1; fi
# SHAPEREF (ASSETS5): the 10 maps that differed on the console (the largest map and the first differing maps) convert to the recorded
# output: 3ds/tests/host.d/shapevk_ref.sha1 (sha1 of the PC converter output, 30 files). Both VK_BITS 17 and 13 must match every sha1.
REFS="sam_11_shape arn_10_shape arn_11_shape arn_12_shape arn_13_shape dgb_03_shape dgb_06_shape dgb_14_shape dgb_18_shape dgb_bt05_shape"
R=$(pwd)/3ds/tests/host.d/shapevk_ref.sha1
rm -rf $v/ref; mkdir -p $v/ref/base/assets/us/mapfs/geom $v/ref/out $v/ref17
for m in $REFS; do cp /work/assets/us/mapfs/geom/$m.bin $v/ref/base/assets/us/mapfs/geom/; done
$v/c13 $v/ref/base $v/ref/out bin 1 $v/ref/out > $v/ref.txt
$v/c17 $v/ref/base $v/ref17 bin 1 $v/ref17 > $v/ref17.txt
rn=$(grep -c . $R)
(cd $v/ref/out && sha1sum -c --quiet $R) > $v/ref13.txt 2>&1 || { echo "shaperef FAIL: VK_BITS 13 differs from the recorded output:"; cat $v/ref13.txt | head -5; exit 1; }
(cd $v/ref17 && sha1sum -c --quiet $R) > $v/ref17c.txt 2>&1 || { echo "shaperef FAIL: VK_BITS 17 differs from the recorded output:"; cat $v/ref17c.txt | head -5; exit 1; }
echo "shaperef ok $rn files of 10 maps"
echo "shapevk ok $n files"
