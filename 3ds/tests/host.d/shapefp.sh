#!/bin/sh
# SHAPEFP (ASSETS5): the converter output does not depend on the float evaluation. The PC build uses SSE (-msse2 -mfpmath=sse
# -ffp-contract=off, the flags of the 3DS build too). A second build uses x87 (-mfpmath=387, extended precision intermediates)
# and must give the same bytes on the largest map (sam_11_shape). Prints "shapefp ok <n> files".
set -e
v=/tmp/shapefp
rm -rf $v; mkdir -p $v/base/assets/us/mapfs/geom $v/sse $v/x87
cp /work/assets/us/mapfs/geom/sam_11_shape.bin $v/base/assets/us/mapfs/geom/
FL="-DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
gcc -m32 -O2 -Wall -msse2 -mfpmath=sse -ffp-contract=off $FL -DND_SC_VK_BITS=13 -o $v/csse 3ds/tools/nd_shape_conv_main.c 3ds/src/nd_shape_conv.c 3ds/src/nd_seam.c 3ds/src/nd_dlc.c 2>/dev/null
gcc -m32 -O2 -Wall -mfpmath=387 -ffp-contract=off $FL -DND_SC_VK_BITS=13 -o $v/cx87 3ds/tools/nd_shape_conv_main.c 3ds/src/nd_shape_conv.c 3ds/src/nd_seam.c 3ds/src/nd_dlc.c 2>/dev/null
$v/csse $v/base $v/sse bin > $v/sse.txt
$v/cx87 $v/base $v/x87 bin > $v/x87.txt
cmp -s $v/sse.txt $v/x87.txt || { echo "shapefp FAIL: the summary lines differ"; exit 1; }
diff -r $v/sse $v/x87 > $v/diff.txt || { echo "shapefp FAIL: output differs between SSE and x87"; head -5 $v/diff.txt; exit 1; }
n=$(ls $v/sse | wc -l)
[ "$n" -ge 3 ] || { echo "shapefp FAIL: no output files"; exit 1; }
echo "shapefp ok $n files"
