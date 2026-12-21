#!/bin/sh
# HOSTTIER: fast
# SETUP2 (PARCONV): the shape converter on 1, 2 and 4 workers writes the same bytes (bin mode: assets/us/mapfs/geom/*_shape.bin, all maps).
# A killed run leaves a cut .nds and a .tmp file: the next run (4 workers) rewrites every file to the serial bytes. The .tmp files are not compared.
# Prints "shapepool ok". Runs in the nd_host_test.sh docker block (cwd /work, gcc -m32, set -e).
FL="-DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
FP="-msse2 -mfpmath=sse -ffp-contract=off"
sp=/tmp/shapepool
rm -rf $sp
mkdir -p $sp/o1 $sp/o2 $sp/o4 $sp/k
sh 3ds/tools/hostlink.sh -m32 -O2 -Wall $FP $FL -o $sp/conv 3ds/tools/nd_shape_conv_main.c 3ds/src/nd_shape_conv.c 3ds/src/nd_seam.c 3ds/src/nd_dlc.c -lpthread || exit 1
for w in 1 2 4; do
    $sp/conv /work $sp/o$w bin $w > $sp/log$w.txt || { cat $sp/log$w.txt; echo "shapepool FAIL: converter with $w workers"; exit 1; }
done
grep '^shapeconv maps' $sp/log1.txt || { echo "shapepool FAIL: no maps line"; exit 1; }
n=$(ls $sp/o1 | wc -l)
[ "$n" -gt 0 ] || { echo "shapepool FAIL: no output files"; exit 1; }
[ -z "$(ls $sp/o1 $sp/o2 $sp/o4 | grep '\.tmp$')" ] || { echo "shapepool FAIL: a .tmp file is left after a run"; exit 1; }
diff -r $sp/o1 $sp/o2 > /dev/null || { echo "shapepool FAIL: 2 workers differ from the serial run"; exit 1; }
diff -r $sp/o1 $sp/o4 > /dev/null || { echo "shapepool FAIL: 4 workers differ from the serial run"; exit 1; }
# killed run: copy of the serial output with one file cut and a stray .tmp file, then a 4 worker run over it
cp -r $sp/o1/. $sp/k/
first=$(ls $sp/k/*.nds | head -1)
head -c 100 "$first" > "$first.cut" && mv "$first.cut" "$first"
echo junk > $sp/k/zz_killed_shape.nds.tmp
$sp/conv /work $sp/k bin 4 > $sp/logk.txt || { cat $sp/logk.txt; echo "shapepool FAIL: rerun over a killed run"; exit 1; }
diff -r -x '*.tmp' $sp/o1 $sp/k > /dev/null || { echo "shapepool FAIL: the rerun differs from the serial run"; exit 1; }
echo "shapepool ok $n files"
