#!/bin/sh
# HOSTTIER: fast
# ORDER3: nd_msnap_gvc (nd_msnap.c) takes its inputs from the model record only (lights, viewport, plan words, shifts).
# Runtime (3ds/tools/nd_msnap_gvc_test.c): walker globals set to two poison sets; 64 random records give bit equal NdGvC in both.
# Seeded fault: a copy of nd_msnap.c reads the walker viewport vp_sx in place of the record vp[0]. The test must FAIL on it.
FP="-msse2 -mfpmath=sse -ffp-contract=off"
FL="-m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -I src -I assets/us -DVERSION=us"
N=build3ds/out/order3; rm -rf $N; mkdir -p $N
# seeded fault: the viewport scale comes from the walker global, not from the record
sed -e 's/c->vp\[0\] = ms_cur->vp\[0\];/c->vp[0] = vp_sx;/' 3ds/src/nd_msnap.c > $N/seedM_msnap.c
cmp -s $N/seedM_msnap.c 3ds/src/nd_msnap.c && { echo "order3 FAIL seed not made"; exit 1; }
build() { sh 3ds/tools/hostlink.sh $FL $FP -I 3ds/tools -o "$1" 3ds/tools/nd_msnap_gvc_test.c "$2" 3ds/src/nd_msnap_in.c 3ds/src/nd_snap_in.c -lm -static -Wl,--unresolved-symbols=ignore-all; }
build $N/t 3ds/src/nd_msnap.c || { echo "order3 FAIL build"; exit 1; }
got=$($N/t 2>&1) || { echo "$got"; echo "order3 FAIL"; exit 1; }
case "$got" in *"recleak gvc ok 64"*) ;; *) echo "$got"; echo "order3 FAIL"; exit 1;; esac
build $N/tr $N/seedM_msnap.c || { echo "order3 FAIL seed build"; exit 1; }
$N/tr > $N/seedM.out 2>&1
grep -q '^FAIL' $N/seedM.out || { echo "order3 seed not seen: $(cat $N/seedM.out)"; exit 1; }
echo "order3 seed output:"; head -3 $N/seedM.out
echo "$got"
echo "order3 ok 64"
