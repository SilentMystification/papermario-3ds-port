#!/bin/sh
# HOSTTIER: slow
# STATELEAK: a draw reads no state of an earlier unrelated draw. Prints `stateleak ok 4`. Runs 3ds/tools/nd_stateleak_test.c (A: the walker
# cconst is not read by a leg 4 model draw; B: the model snap keeps its own dual_on; C: the sky restores fog, blend, prim, env) and
# D (the text of the walker model call in pm_gpu.c has no read of gs.r_mix, r_mixcol, gs.r_zmark, r_replace or cconst). Each seeded
# fault (A, B, C, D) must print FAIL.
FP="-msse2 -mfpmath=sse -ffp-contract=off"
FL="-m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -I src -I assets/us -DVERSION=us"
RO=/tmp # HOSTD2: read-only inputs of nd_host_test.sh
LIBS="3ds/tools/nd_xf_link_stub.c 3ds/src/nd_xf.c 3ds/src/nd_rec.c 3ds/src/nd_snap_in.c 3ds/tools/nd_gx_host.c 3ds/src/nd_ds.c 3ds/tools/nd_op.c 3ds/src/nd_mtx.c 3ds/src/nd_tmpl.c 3ds/src/nd_texwin.c 3ds/tools/nd_host_stub.c 3ds/src/nd_msnap_in.c $RO/ndcomb.o $RO/ndcombs.c $RO/ndlogs.c -lm"
N=/tmp/stateleak; rm -rf $N; mkdir -p $N/seedC
# the sky lines of background.c: the SV line declares sv_, the RS line restores (C)
awk '/uint32_t sv_\[5\]/' src/background.c > $N/sv.inc
awk '/STATELEAK-RS/' src/background.c > $N/rs.inc
[ -s $N/sv.inc ] && [ -s $N/rs.inc ] || { echo "stateleak FAIL extract sky lines"; exit 1; }
cp $N/sv.inc $N/seedC/sv.inc
sed 's/nd_nr(ND_FS_W0(ND_FS_FOG, 0u), svf); //' $N/rs.inc > $N/seedC/rs.inc
cmp -s $N/seedC/rs.inc $N/rs.inc && { echo "stateleak seed C not made"; exit 1; }
# seeded faults: A the walker cconst at nd_model.c, B the old dual_on of nd_msnap.c, D the old zmark read of pm_gpu.c
sed 's/co\.cc_on ? co\.cc : 0u/c->cconst/' 3ds/src/nd_model.c > $N/seedA_model.c
cmp -s $N/seedA_model.c 3ds/src/nd_model.c && { echo "stateleak seed A not made"; exit 1; }
sed 's/c->dual_on = (int)ms_cur->d_dual;/c->dual_on = nd_ap->in.dual_on;/' 3ds/src/nd_msnap.c > $N/seedB_msnap.c
cmp -s $N/seedB_msnap.c 3ds/src/nd_msnap.c && { echo "stateleak seed B not made"; exit 1; }
sed 's/^    c\.dview = dv_mode();/    c.zmark = gs.r_zmark; c.zn = gs.r_zmark_zn;\n&/' 3ds/src/pm_gpu.c > $N/seedD_pm_gpu.c
cmp -s $N/seedD_pm_gpu.c 3ds/src/pm_gpu.c && { echo "stateleak seed D not made"; exit 1; }
# weak.c: link stubs for the symbols of nd_rec.c that this link does not define (the test never runs them; weak, so a real definition wins)
cat > $N/weak.c <<'EOF'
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
EOF
# build <out> <nd_model.c> <include dir with sv.inc and rs.inc>
build() { sh 3ds/tools/hostlink.sh $FL $FP -I "$3" -I 3ds/tools -o "$1" 3ds/tools/nd_stateleak_test.c "$2" $LIBS $N/weak.c; }
# B (text): nd_msnap.c reads the record's dual_on in its one line (the runtime part is in the test)
textB() { [ "$(grep -cF 'ms_cur->d_dual' "$1")" = 1 ]; }
textB 3ds/src/nd_msnap.c || { echo "stateleak FAIL B text"; exit 1; }
textB $N/seedB_msnap.c && { echo "stateleak seed B not seen"; exit 1; }
build $N/t 3ds/src/nd_model.c $N || { echo "stateleak FAIL build"; exit 1; }
got=$($N/t 2>&1) || { echo "$got"; echo "stateleak FAIL"; exit 1; }
case "$got" in *"stateleak bc ok"*) ;; *) echo "$got"; echo "stateleak FAIL"; exit 1;; esac
# seed_fail <name> <out>: the seeded binary must print a FAIL line
seed_fail() { "$2" > $N/$1.out 2>&1; grep -q '^FAIL' $N/$1.out || { echo "stateleak seed $1 not seen: $(cat $N/$1.out)"; exit 1; }; }
# E3 (text): the leg 4 constant of the model draw is this record's (co.cc_on), not the walker cconst (nd_model.c NdTevIn)
textE3() { grep -qF 'prim, co.cc_on ? co.cc : 0u, c->mixcol }' "$1" && ! grep -qF 'prim, c->cconst, c->mixcol }' "$1"; }
textE3 3ds/src/nd_model.c || { echo "stateleak FAIL E3 text"; exit 1; }
textE3 $N/seedA_model.c && { echo "stateleak seed E3 not seen"; exit 1; }
build $N/sc 3ds/src/nd_model.c $N/seedC || { echo "stateleak FAIL seed C build"; exit 1; }
seed_fail C $N/sc
# checkD <pm_gpu.c>: the text from the first `NdMCtx c;` to the model draw call, comments removed, has no walker read (0 = clean)
checkD() {
  awk 'BEGIN { on = 0 } /NdMCtx c;/ && !on { on = 1 } on { print } on && /nd_model_draw\(rec, &c/ { exit }' "$1" > $N/d_region.txt
  awk 'BEGIN { inc = 0 } { line = $0; out = ""; while (1) { if (inc) { p = index(line, "*/"); if (p == 0) { line = ""; break } line = substr(line, p + 2); inc = 0 } p = index(line, "/*"); if (p == 0) { out = out line; break } out = out substr(line, 1, p - 1); line = substr(line, p + 2); inc = 1 } print out }' $N/d_region.txt > $N/d_code.txt
  grep -qE 'gs\.r_mix|r_mixcol|gs\.r_zmark|= r_replace|= cconst' $N/d_code.txt && return 1
  return 0
}
checkD 3ds/src/pm_gpu.c || { echo "stateleak FAIL D"; exit 1; }
checkD $N/seedD_pm_gpu.c && { echo "stateleak seed D not seen"; exit 1; }
# D2 (text): the sprite rgb scale of pm_gpu.c reads its own gv boost, not the walker's rgb_scale (E7)
checkD2() { grep -qF '(gv.boost ? 2 : 1);' "$1" && ! grep -qF ': rgb_scale;' "$1"; }
sed 's/(gv\.boost ? 2 : 1);/rgb_scale;/' 3ds/src/pm_gpu.c > $N/seedD2_pm_gpu.c
cmp -s $N/seedD2_pm_gpu.c 3ds/src/pm_gpu.c && { echo "stateleak seed D2 not made"; exit 1; }
checkD2 3ds/src/pm_gpu.c || { echo "stateleak FAIL D2"; exit 1; }
checkD2 $N/seedD2_pm_gpu.c && { echo "stateleak seed D2 not seen"; exit 1; }
# D3 (text): the sky-less render sync skip of nd_snap.c keeps the mix (E6)
checkD3() { grep -qF 'pm_gpu_set_mix(nd_ap->mixk, nd_ap->mixc); nd_c0w &= ~2u; return; }' "$1"; }
sed 's/pm_gpu_set_mix(nd_ap->mixk, nd_ap->mixc); //' 3ds/src/nd_snap.c > $N/seedD3_snap.c
cmp -s $N/seedD3_snap.c 3ds/src/nd_snap.c && { echo "stateleak seed D3 not made"; exit 1; }
checkD3 3ds/src/nd_snap.c || { echo "stateleak FAIL D3"; exit 1; }
checkD3 $N/seedD3_snap.c && { echo "stateleak seed D3 not seen"; exit 1; }
echo "stateleak ok 7"
