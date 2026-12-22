#!/bin/sh
# HOSTTIER: fast
# ITEMFX1: the four parts of the got_item_outline window (src/effects/got_item_outline.c) all draw. Part 0 (vertex load of 16 slots) runs on the
# native entity path, which ends with nd_vtx_native_end (nd_geom.c); parts 1-3 are triangle lists with no vertex load and read its slots.
# Runtime (3ds/tools/nd_itemfx1_test.c, real asset lists, nd_geom.c): 8 of 8 triangles reach the ring test, none drops for a dead slot.
# Control: nd_geom.c without the restore call (the old end of nd_eg_run: slots cleared only) must FAIL. Text: nd_eg_run ends with nd_vtx_native_end.
FL="-m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -I src -I assets/us -DVERSION=us"
N=/tmp/itemfx1; rm -rf $N; mkdir -p $N
sed 's/nd_vtx_restore(); \/\* ITEMFX1 \*\///' 3ds/src/nd_geom.c > $N/ctl_geom.c
cmp -s $N/ctl_geom.c 3ds/src/nd_geom.c && { echo "itemfx1 FAIL control not made"; exit 1; }
build() { sh 3ds/tools/hostlink.sh $FL -o "$1" 3ds/tools/nd_itemfx1_test.c 3ds/tools/nd_itemfx1_gfx.c 3ds/tools/nd_itemfx1_stub.c "$2" -static -Wl,--unresolved-symbols=ignore-all; }
build $N/t 3ds/src/nd_geom.c || { echo "itemfx1 FAIL build"; exit 1; }
got=$($N/t 2>&1) || { echo "$got"; echo "itemfx1 FAIL"; exit 1; }
case "$got" in *"itemfx1 ok 8"*) ;; *) echo "$got"; echo "itemfx1 FAIL"; exit 1;; esac
build $N/tc $N/ctl_geom.c || { echo "itemfx1 FAIL control build"; exit 1; }
$N/tc > $N/ctl.out 2>&1 && { echo "itemfx1 FAIL control passed"; cat $N/ctl.out; exit 1; }
grep -q '^FAIL native' $N/ctl.out || { echo "itemfx1 FAIL control: not the native fail: $(cat $N/ctl.out)"; exit 1; }
tr -d '\r' < 3ds/src/nd_ent.c | grep -qF 'nd_vtx_native_end(k->fw, k->nops);' || { echo "itemfx1 FAIL text: nd_eg_run end"; exit 1; }
echo "control: $(head -1 $N/ctl.out)"
echo "itemfx1 ok 8 (control fails)"
