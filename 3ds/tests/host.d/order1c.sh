#!/bin/sh
# HOSTTIER: slow
sh 3ds/tools/game_local.sh need 3ds/tests/corpus/order1_sample.gvin || exit 0  # GAMELOCAL: skipped (not run) when the local game file is missing
# ORDER1c (GVIN1): the order test on real records. The corpus is a gvin dump (nd_geom.c gvin_dump, switch gvin): 3ds/tests/corpus/order1_sample.gvin
# (the synthetic records of `nd_order_test --emit`). The orchestrator records the console dumps (switch gvin) for mac_01, mim_01, isk_02, tik_01 and the Kamek intro.
# Console recording: switches gvin and loglevel=2 (gvin_dump uses pm_log, the info level; the default level is warn).
# Prints `order ok 200 corpus <n> records` and `order1c ok 200`.
# Seeded fault (ND_ORDER_SEED: a record field changes between the reference and the shuffled orders): must FAIL.
FP="-msse2 -mfpmath=sse -ffp-contract=off"
FL="-m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -I src -I assets/us -DVERSION=us"
RO=/tmp
LIBS="3ds/tools/nd_xf_link_stub.c 3ds/src/nd_xf.c 3ds/src/nd_rec.c 3ds/src/nd_snap_in.c 3ds/tools/nd_gx_host.c 3ds/src/nd_ds.c 3ds/tools/nd_op.c 3ds/src/nd_mtx.c 3ds/src/nd_tmpl.c 3ds/src/nd_texwin.c 3ds/tools/nd_host_stub.c 3ds/src/nd_msnap_in.c $RO/ndcomb.o $RO/ndcombs.c $RO/ndlogs.c -lm"
N=/tmp/order1c; rm -rf $N; mkdir -p $N
S=3ds/tests/corpus/order1_sample.gvin
cat > $N/weak.c <<'WEAK'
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
WEAK
build() { sh 3ds/tools/hostlink.sh $FL $FP -I 3ds/tools -o "$1" 3ds/tools/nd_order_test.c 3ds/src/nd_model.c $LIBS $N/weak.c; }
build $N/t || { echo "order1c FAIL build"; exit 1; }
[ -f $S ] || { echo "order1c FAIL no corpus $S"; exit 1; }
got=$($N/t --corpus $S 2>&1) || { echo "$got"; echo "order1c FAIL"; exit 1; }
case "$got" in *"order ok 200 corpus"*) ;; *) echo "$got"; echo "order1c FAIL"; exit 1;; esac
sh 3ds/tools/hostlink.sh $FL $FP -I 3ds/tools -DND_ORDER_SEED -o $N/tr 3ds/tools/nd_order_test.c 3ds/src/nd_model.c $LIBS $N/weak.c || { echo "order1c FAIL seed build"; exit 1; }
$N/tr --corpus $S > $N/seed.out 2>&1
grep -q '^FAIL' $N/seed.out || { echo "order1c seed not seen: $(cat $N/seed.out)"; exit 1; }
echo "order1c seed output:"; head -3 $N/seed.out
echo "$got"
echo "order1c ok 200"
