#!/bin/sh
# HOSTTIER: slow
# FOGMIX1: the fog factor of a model draw follows the record's mix kind 2, not a walker global. Prints `fogmix ok 3`.
# Runtime (3ds/tools/nd_fogmix_test.c, nd_gv_params of nd_model.c): switch 1 gives the fog factor, switch 0 and zc not ok give none.
# Text: the switch is set by the caller from the record (nd_model_set.c gc.fogmix = c0->r_mix == 2, pm_gpu.c spr_mix == 2), read by
# pm_gbi_gv_at (nd_geom.c) from gc only, the walker keeps fogmix_on (nd_apw_gvc), and the snap skip sets fogmix_on (nd_snap.c).
# Seeded faults: the global read in nd_geom.c and the switch ignored in nd_model.c must FAIL.
FP="-msse2 -mfpmath=sse -ffp-contract=off"
FL="-m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -I src -I assets/us -DVERSION=us"
RO=/tmp
LIBS="3ds/tools/nd_xf_link_stub.c 3ds/src/nd_xf.c 3ds/src/nd_rec.c 3ds/src/nd_snap_in.c 3ds/tools/nd_gx_host.c 3ds/src/nd_ds.c 3ds/tools/nd_op.c 3ds/src/nd_mtx.c 3ds/src/nd_tmpl.c 3ds/src/nd_texwin.c 3ds/tools/nd_host_stub.c 3ds/src/nd_msnap_in.c $RO/ndcomb.o $RO/ndcombs.c $RO/ndlogs.c -lm"
N=/tmp/fogmix1; rm -rf $N; mkdir -p $N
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
# seeded runtime fault: nd_gv_params takes the fog factor without the switch
sed 's/if (in->fogmix && in->fog) {/if (in->fog) {/' 3ds/src/nd_model.c > $N/seedR_model.c
cmp -s $N/seedR_model.c 3ds/src/nd_model.c && { echo "fogmix1 FAIL seed R not made"; exit 1; }
build() { sh 3ds/tools/hostlink.sh $FL $FP -I 3ds/tools -o "$1" 3ds/tools/nd_fogmix_test.c "$2" $LIBS $N/weak.c; }
build $N/t 3ds/src/nd_model.c || { echo "fogmix1 FAIL build"; exit 1; }
got=$($N/t 2>&1) || { echo "$got"; echo "fogmix1 FAIL"; exit 1; }
case "$got" in *"fogmix ok 3"*) ;; *) echo "$got"; echo "fogmix1 FAIL"; exit 1;; esac
build $N/tr $N/seedR_model.c || { echo "fogmix1 FAIL seed R build"; exit 1; }
$N/tr > $N/seedR.out 2>&1; grep -q '^FAIL' $N/seedR.out || { echo "fogmix1 seed R not seen: $(cat $N/seedR.out)"; exit 1; }
# text: the routing. T1 pm_gbi_gv_at reads the caller's switch only
grep -qF 'in.fogmix = gc->fogmix && (geo & G_FOG);' 3ds/src/nd_geom.c || { echo "fogmix1 FAIL T1 nd_geom.c"; exit 1; }
sed 's/in\.fogmix = gc->fogmix && (geo & G_FOG);/in.fogmix = fogmix_on \&\& (geo \& G_FOG);/' 3ds/src/nd_geom.c > $N/seedT1_geom.c
cmp -s $N/seedT1_geom.c 3ds/src/nd_geom.c && { echo "fogmix1 seed T1 not made"; exit 1; }
grep -qF 'in.fogmix = gc->fogmix' $N/seedT1_geom.c && { echo "fogmix1 seed T1 not seen"; exit 1; }
# T2 the model draw sets the switch from the record mix kind 2 and refuses the fog mix without the GPU fog factor
grep -qF 'gc.fogmix = c0->r_mix == 2;' 3ds/src/nd_model_set.c || { echo "fogmix1 FAIL T2 model"; exit 1; }
grep -qF 'c0->r_mix == 2 && (rng[r].geom & G_FOG) && !gv_fog_gpu_ok()' 3ds/src/nd_model_set.c || { echo "fogmix1 FAIL T2 refusal"; exit 1; }
# T3 the sprite sets its switch from its own mix kind 2 before its gv
grep -qF 'gc.fogmix = spr_mix == 2;' 3ds/src/pm_gpu.c || { echo "fogmix1 FAIL T3 sprite"; exit 1; }
# T4 the walker keeps the global fogmix_on, and the snap skip sets it with the mix (E6)
grep -qF 'c->fogmix = fogmix_on;' 3ds/src/nd_snap.c || { echo "fogmix1 FAIL T4 walker"; exit 1; }
grep -qF 'fogmix_on = nd_ap->mixk == 2; /* FOGMIX1 */ pm_gpu_set_mix(nd_ap->mixk, nd_ap->mixc);' 3ds/src/nd_snap.c || { echo "fogmix1 FAIL T4 skip"; exit 1; }
echo "fogmix1 ok 3"
