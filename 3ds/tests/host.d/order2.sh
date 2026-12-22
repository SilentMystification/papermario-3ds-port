#!/bin/sh
# HOSTTIER: slow
# ORDER2: pm_gbi_gv_at (nd_geom.c) takes its walker inputs from the NdGvC record only. Prints `geomrec ok 64 records 2 poisons`.
# Runtime (3ds/tools/nd_geomrec_test.c): the walker globals (lt, lt_n, lk, cur_plan, comb_mode5, plan_active, vp, nd_bo) are set to two
# poison sets; 64 random records must give bit equal NdGvP (memcmp) in both.
# Seeded fault: a copy of nd_geom.c reads cur_plan.vtx (a walker global) in place of gc->plan_vtx. The test must FAIL on it.
FP="-msse2 -mfpmath=sse -ffp-contract=off"
FL="-m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -I src -I assets/us -DVERSION=us"
RO=/tmp
LIBS="3ds/tools/nd_xf_link_stub.c 3ds/src/nd_xf.c 3ds/src/nd_rec.c 3ds/src/nd_snap_in.c 3ds/tools/nd_gx_host.c 3ds/src/nd_ds.c 3ds/tools/nd_op.c 3ds/src/nd_mtx.c 3ds/src/nd_tmpl.c 3ds/src/nd_texwin.c 3ds/tools/nd_host_stub.c 3ds/src/nd_msnap_in.c $RO/ndcomb.o $RO/ndcombs.c $RO/ndlogs.c -lm"
N=/tmp/order2; rm -rf $N; mkdir -p $N
cat > $N/weak.c <<'EOW'
#include <stdint.h>
__attribute__((weak)) void pm_log_e(const char* fmt, ...) { (void)fmt; }
__attribute__((weak)) void pm_log_w(const char* fmt, ...) { (void)fmt; }
__attribute__((weak)) void pm_log_evt(const char* fmt, ...) { (void)fmt; }
__attribute__((weak)) void pm_fatal_stop(const char* msg) { (void)msg; }
__attribute__((weak)) void nd_snapchk_tri(void) {}
__attribute__((weak)) unsigned char nd_snap_rpend;
__attribute__((weak)) int pm_debug_has(const char* word) { (void)word; return 0; }
__attribute__((weak)) unsigned pm_dbg_gen; /* GVIN1: PMDL("gvin") in pm_gbi_gv_at reads the switch generation */
__attribute__((weak)) void nd_walk_spr(void) {}
EOW
# seeded fault: the plan vertex colour comes from the walker global cur_plan, not from the record
sed -e 's/unpack8(gc->plan_vtx, in.vc);/unpack8(cur_plan.vtx, in.vc);/' 3ds/src/nd_geom.c > $N/seedG_geom.c
cmp -s $N/seedG_geom.c 3ds/src/nd_geom.c && { echo "order2 FAIL seed not made"; exit 1; }
build() { sh 3ds/tools/hostlink.sh $FL $FP -I 3ds/tools -o "$1" 3ds/tools/nd_geomrec_test.c "$2" 3ds/src/nd_model.c $LIBS $N/weak.c -lm -static -Wl,--unresolved-symbols=ignore-all; }
build $N/t 3ds/src/nd_geom.c || { echo "order2 FAIL build"; exit 1; }
got=$($N/t 2>&1) || { echo "$got"; echo "order2 FAIL"; exit 1; }
case "$got" in *"geomrec ok 64"*) ;; *) echo "$got"; echo "order2 FAIL"; exit 1;; esac
build $N/tr $N/seedG_geom.c || { echo "order2 FAIL seed build"; exit 1; }
$N/tr > $N/seedG.out 2>&1
grep -q '^FAIL' $N/seedG.out || { echo "order2 seed not seen: $(cat $N/seedG.out)"; exit 1; }
echo "order2 seed output:"; head -3 $N/seedG.out
echo "$got"
echo "order2 ok 64"
