#!/bin/sh
# HOSTTIER: fast
# WINDOWS6 (seg): nd_seg_render with the render signature skip (nd_snap.c) leaves the GPU state, sr_sig, sr_ok and fogmix_on equal to the old path
# (the same body with no skip: nd_render_state, nd_snap_mix, nd_render_apply) after every call. The harness includes a copy of nd_snap.c, links
# nd_set.c, nd_tmpl.c and nd_snap_in.c, and records the effective GPU state of the pm_gpu setter stubs. Sequence: pane, room, shroud (mix), each
# with a repeat (the skip), and the zmark of a case 6 model (gv_epoch_enter) set between the calls. The seed removes the zmark reset of the skip:
# the test must fail.
T=/tmp/w6seg
rm -rf $T; mkdir -p $T
F="-m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -I 3ds/src -I src -I assets/us -DVERSION=us -I $T"
tr -d '\r' < 3ds/src/nd_snap.c > $T/nd_snap_under.c
[ -s $T/nd_snap_under.c ] || { echo "windows6seg FAIL: no nd_snap.c"; exit 1; }
# the host copy of libctru f32tof24 (nd_tmpl.c calls it), as wpane.sh
sed -n '/^uint32_t f32tof24/,/^}/p' 3ds/tools/nd_dual_test.c > $T/f32.inc
[ -s $T/f32.inc ] || { echo "windows6seg FAIL: no f32tof24"; exit 1; }
cat > $T/w6seg_t.c <<'EOT'
#include <stdio.h>
#include <string.h>
#include "nd_snap_under.c"
extern unsigned sr_sig; extern int sr_ok; extern int fogmix_on;
/* stubs of the pm_gpu setters: the effective state (a set writes its value; the real setters compare first, so the state is the same) */
typedef struct { int nocol, mixk, memb, zcmp, zupd, blend, atest, decal, zm; unsigned mixc, dbgm, rs0, rs1; int rs2; } GSt;
static GSt G;
void pm_gpu_set_mix(int on, unsigned rgba) { G.mixk = on; G.mixc = on ? rgba : 0u; }
void pm_gpu_set_nocolor(int on) { G.nocol = on; }
void pm_gpu_set_memblend(int on) { G.memb = on; }
void pm_gpu_set_render(int zc, int zu, int bl, int at, int de) { G.zcmp = zc; G.zupd = zu; G.blend = bl; G.atest = at; G.decal = de; }
void pm_gpu_set_zmark(int on, float zn) { (void)zn; G.zm = on; }
void pm_gpu_dbg_mode(unsigned m) { G.dbgm = m; }
void pm_gpu_render_src(unsigned h, unsigned l, int d) { G.rs0 = h; G.rs1 = l; G.rs2 = d; }
/* the data and calls of nd_set.c and nd_snap.c that the paths read */
int pm_nofog = 0;
unsigned pm_dbg_gen = 1u;
int pm_debug_has(const char* w) { (void)w; return 0; }
int pm_ph_cen = 0; /* gp_on() (nd_int.h) reads it */
unsigned nd_ent_rfull, nd_ent_in;
unsigned char nd_c0w;
typedef struct { unsigned sig, sr_ok, fogmix; GSt g; } Rec;
#define NSTEP 160
static Rec rec[NSTEP];
static NdGs gst[3];
static NdSnapChk snap;
/* the old path: the body of nd_seg_render with no skip */
static void old_seg(const NdGs* g) {
    NdRender rs; unsigned mixc = 0;
    memset(&rs, 0, sizeof rs);
    nd_render_state(g->omh, g->oml, 0, &rs);
    const int mixk = nd_snap_mix(g->oml, nd_ap->fogc, nd_ap->blendc, pm_nofog, &mixc);
    nd_render_apply(&rs, mixk, mixc, g->omh, g->oml, g->oml ^ (g->omh * 2654435761u) ^ g->geom);
}
static void reset_all(void) { memset(&G, 0, sizeof G); sr_ok = 0; sr_sig = 0; fogmix_on = 0; nd_c0w = 0; }
/* one run of the sequence: new (skip) or old; rec[] gets the state after each call */
static void run(int use_new) {
    reset_all();
    int n = 0;
    for (int p = 0; p < 20; p++) {
        for (int k = 0; k < 8; k++) {
            /* pane, pane, room, room, shroud, shroud, room, room: a repeat of the state is the skip */
            static const int order[8] = { 0, 0, 1, 1, 2, 2, 1, 1 };
            const int which = order[k];
            snap.fogc = 0x11223300u + (unsigned)(p * 0x100); snap.blendc = 0x55667700u + (unsigned)(k * 0x100);
            nd_ap = &snap;
            pm_gpu_set_zmark(1, 0.5f); /* gv_epoch_enter of a case 6 model between two calls */
            if (use_new) nd_seg_render(&gst[which]); else old_seg(&gst[which]);
            rec[n].sig = sr_sig; rec[n].sr_ok = (unsigned)sr_ok; rec[n].fogmix = (unsigned)fogmix_on; rec[n].g = G;
            n++;
        }
    }
}
static Rec rec_new[NSTEP];
int main(void) {
    gst[0].oml = 0x50503230u; gst[0].omh = 0u; gst[0].geom = 0x11u; /* pane */
    gst[1].oml = 0x00504f50u; gst[1].omh = 0u; gst[1].geom = 0x22u; /* room */
    gst[2].oml = 0x84000000u; gst[2].omh = 0u; gst[2].geom = 0x33u; /* shroud: the colour mix (mixk 1) */
    run(1);
    memcpy(rec_new, rec, sizeof rec);
    run(0);
    int bad = 0, skips = 0;
    for (int i = 0; i < NSTEP; i++) {
        if (memcmp(&rec_new[i], &rec[i], sizeof rec[i]) != 0) { bad++; if (bad <= 5) printf("step %d differs: new mixk %d zm %d, old mixk %d zm %d\n", i, rec_new[i].g.mixk, rec_new[i].g.zm, rec[i].g.mixk, rec[i].g.zm); }
    }
    for (int i = 1; i < NSTEP; i++) if (rec[i].sig == rec[i - 1].sig) skips++;
    printf("windows6seg steps %d repeats %d mismatches %d\n", NSTEP, skips, bad);
    if (bad) { printf("windows6seg FAIL %d\n", bad); return 1; }
    printf("windows6seg ok\n");
    return 0;
}
EOT
cat $T/f32.inc >> $T/w6seg_t.c
gcc $F -c -o $T/nd_set.o 3ds/src/nd_set.c || { echo "windows6seg FAIL build nd_set"; exit 1; }
gcc $F -c -o $T/nd_tmpl.o 3ds/src/nd_tmpl.c || { echo "windows6seg FAIL build nd_tmpl"; exit 1; }
gcc $F -c -o $T/nd_snap_in.o 3ds/src/nd_snap_in.c || { echo "windows6seg FAIL build nd_snap_in"; exit 1; }
gcc $F -c -o $T/harness.o $T/w6seg_t.c || { echo "windows6seg FAIL build harness"; exit 1; }
gcc -m32 -o $T/t $T/harness.o $T/nd_set.o $T/nd_tmpl.o $T/nd_snap_in.o -static -lm -Wl,--unresolved-symbols=ignore-all || { echo "windows6seg FAIL link"; exit 1; }
$T/t || { echo "windows6seg FAIL"; exit 1; }
# the seed: the zmark reset of the skip removed; the repeat then keeps the case 6 zmark: the test must fail
sed 's/pm_gpu_set_zmark(0, 0.f); pm_gpu_dbg_mode(g->oml);/pm_gpu_dbg_mode(g->oml);/' $T/nd_snap_under.c > $T/seed.c
mkdir -p $T/seedd && cp $T/seed.c $T/seedd/nd_snap_under.c
cmp -s $T/seed.c $T/nd_snap_under.c && { echo "windows6seg seed not made"; exit 1; }
F2=$(echo "$F" | sed "s|-I $T|-I $T/seedd|")
cp $T/w6seg_t.c $T/seedd/w6seg_t.c
gcc $F2 -c -o $T/harness_seed.o $T/seedd/w6seg_t.c || { echo "windows6seg seed build FAIL"; exit 1; }
gcc -m32 -o $T/ts $T/harness_seed.o $T/nd_set.o $T/nd_tmpl.o $T/nd_snap_in.o -static -lm -Wl,--unresolved-symbols=ignore-all || { echo "windows6seg seed link FAIL"; exit 1; }
if $T/ts > /dev/null; then echo "windows6seg FAIL: the seeded fault passed"; exit 1; fi
echo "windows6seg seed ok"
