#!/bin/sh
# HOSTTIER: slow
# ORDER1: the draw params of nd_gv_params (nd_model.c) do not depend on the order of the draws. Prints `order ok 200 ...`.
# Runtime (3ds/tools/nd_order_test.c): 48 random records, identity order as reference, 200 shuffled orders, each draw bit equal (memcmp).
# Seeded fault: nd_gv_params reads the fog switch of the previous draw (a walker-global style leak). The test must FAIL on it.
# Not reached: pm_gbi_gv_at (nd_geom.c) reads the walker lt, lt_n, nd_bo and cur_plan (see the header of nd_order_test.c).
FP="-msse2 -mfpmath=sse -ffp-contract=off"
FL="-m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -I src -I assets/us -DVERSION=us"
RO=/tmp
LIBS="3ds/tools/nd_xf_link_stub.c 3ds/src/nd_xf.c 3ds/src/nd_rec.c 3ds/src/nd_snap_in.c 3ds/tools/nd_gx_host.c 3ds/src/nd_ds.c 3ds/tools/nd_op.c 3ds/src/nd_mtx.c 3ds/src/nd_tmpl.c 3ds/src/nd_texwin.c 3ds/tools/nd_host_stub.c 3ds/src/nd_msnap_in.c $RO/ndcomb.o $RO/ndcombs.c $RO/ndlogs.c -lm"
N=/tmp/order1; rm -rf $N; mkdir -p $N
cat > $N/weak.c <<'EOF'
#include <stdint.h>
__attribute__((weak)) void pm_log_e(const char* fmt, ...) { (void)fmt; }
__attribute__((weak)) void pm_log_w(const char* fmt, ...) { (void)fmt; }
__attribute__((weak)) void pm_log_evt(const char* fmt, ...) { (void)fmt; }
__attribute__((weak)) void pm_fatal_stop(const char* msg) { (void)msg; }
__attribute__((weak)) void nd_rm_dev(void) {}
__attribute__((weak)) void nd_texrect_run(void) {}
__attribute__((weak)) void nd_walk_ent(void) {}
__attribute__((weak)) void nd_walk_rec_model(void) {}
__attribute__((weak)) void nd_walk_spr(void) {}
__attribute__((weak)) unsigned nd_mkey_a[64];
__attribute__((weak)) int gCurrentDisplayContextIndex;
__attribute__((weak)) void* gMainGfxPos;
__attribute__((weak)) void* gMapShapeData;
__attribute__((weak)) char __end__[1];
__attribute__((weak)) int pm_debug_has(const char* word) { (void)word; return 0; }
__attribute__((weak)) int pm_interp_repl;
__attribute__((weak)) const float (*pm_interp_find(const void* m))[4] { (void)m; return 0; }
__attribute__((weak)) uint32_t f32tof24(float f) { (void)f; return 0u; }
EOF
# seeded fault: the fog switch comes from a file-scope variable that keeps the value of the previous call (a walker-global leak)
sed -e '/^void nd_gv_params(/i static int nd_seed_fm(const NdGvIn* in) { static int walk_fm; int r = walk_fm; walk_fm = in->fogmix; return r; }' \
    -e 's/if (in->fogmix && in->fog) {/if (nd_seed_fm(in) \&\& in->fog) {/' 3ds/src/nd_model.c > $N/seedO_model.c
cmp -s $N/seedO_model.c 3ds/src/nd_model.c && { echo "order1 FAIL seed not made"; exit 1; }
build() { sh 3ds/tools/hostlink.sh $FL $FP -I 3ds/tools -o "$1" 3ds/tools/nd_order_test.c "$2" $LIBS $N/weak.c; }
build $N/t 3ds/src/nd_model.c || { echo "order1 FAIL build"; exit 1; }
got=$($N/t 2>&1) || { echo "$got"; echo "order1 FAIL"; exit 1; }
case "$got" in *"order ok 200"*) ;; *) echo "$got"; echo "order1 FAIL"; exit 1;; esac
build $N/tr $N/seedO_model.c || { echo "order1 FAIL seed build"; exit 1; }
$N/tr > $N/seedO.out 2>&1
grep -q '^FAIL' $N/seedO.out || { echo "order1 seed not seen: $(cat $N/seedO.out)"; exit 1; }
echo "order1 seed output:"; head -3 $N/seedO.out
echo "$got"
echo "order1 ok 200"
