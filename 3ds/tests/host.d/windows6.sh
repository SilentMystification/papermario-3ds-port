#!/bin/sh
# HOSTTIER: fast
# WINDOWS6: the GPU render setters flush only on a state change. The five setters (pm_gpu_set_mix, _nocolor, _memblend, _render, _zmark) are
# cut from 3ds/src/pm_gpu.c by awk and compiled with a harness (flush() counts the calls). The harness applies a pane state and a room state
# in the nd_render_apply order, 20 pairs, and checks each apply's flush count against the state changes of the shadow model. A repeat of
# the same state must flush 0 times. The seed removes the compare of pm_gpu_set_render: the test must fail.
T=/tmp
S=$T/w6_setters.c
awk '{ sub(/\r$/, "") }
/^void pm_gpu_set_(nocolor|zmark|render|mix|memblend)\(/ { on = 1 }
on { print }
on && /^}/ { on = 0 }
on && /^void .*\}[ \t]*$/ { on = 0 }' 3ds/src/pm_gpu.c > $S
[ "$(grep -c '^void pm_gpu_set_' $S)" = 5 ] || { echo "windows6 FAIL: the five setters not cut from pm_gpu.c"; exit 1; }
cat > $T/w6_h.c <<'EOT'
#include <stdio.h>
#include <string.h>
static struct { int r_nocol, r_zmark, r_zcmp, r_zupd, r_blend, r_atest, r_decal, r_mix; float r_zmark_zn; } gs;
static struct { struct { float x, y, z, w; } r[4]; } gv_post;
static unsigned r_mixcol, r_memblend, nflush;
#define flush() do { nflush++; } while (0)
EOT
cat >> $T/w6_h.c < $S
cat >> $T/w6_h.c <<'EOT'
/* the recorded states of nd_render_apply (pane: nocol 1, no mix, no memblend; room: nocol 0, colour mix, memblend 1) */
struct St { int mixk; unsigned mixc; int nocol; int set_memb; int memb; int zcmp, zupd, blend, atest, decal; };
static const struct St pane = { 0, 0u, 1, 0, 0, 1, 1, 0, 0, 0 };
static const struct St room = { 1, 0x11223344u, 0, 1, 1, 1, 0, 1, 0, 1 };
/* shadow: the state the setters must hold; chg counts the calls whose value differs (the real state changes) */
static struct St sh; static int sh_zm;
static int chg;
static void apply(const struct St* s) {
    chg = 0;
    if (s->mixk == 0 ? (sh.mixk != 0) : (sh.mixk != s->mixk || sh.mixc != s->mixc)) chg++;
    pm_gpu_set_mix(s->mixk, s->mixc); /* the nd_render_apply order */
    if (s->nocol != sh.nocol) chg++;
    pm_gpu_set_nocolor(s->nocol);
    if (s->set_memb) { if (s->memb != sh.memb) chg++; pm_gpu_set_memblend(s->memb); }
    if (s->zcmp != sh.zcmp || s->zupd != sh.zupd || s->blend != sh.blend || s->atest != sh.atest || s->decal != sh.decal) { chg++; sh_zm = 0; }
    pm_gpu_set_render(s->zcmp, s->zupd, s->blend, s->atest, s->decal);
    if (sh_zm != 0) chg++;
    pm_gpu_set_zmark(0, 0.f);
    sh_zm = 0;
    sh.mixk = s->mixk; sh.mixc = s->mixk ? s->mixc : 0u; sh.nocol = s->nocol;
    if (s->set_memb) sh.memb = s->memb;
    sh.zcmp = s->zcmp; sh.zupd = s->zupd; sh.blend = s->blend; sh.atest = s->atest; sh.decal = s->decal;
}
int main(void) {
    int bad = 0, total = 0, fails = 0;
    memset(&sh, 0, sizeof sh);
    for (int p = 0; p < 20; p++) {
        unsigned before = nflush;
        apply(&pane); total += chg;
        if (nflush - before != (unsigned)chg) { bad++; printf("pane %d: flushes %u, state changes %d\n", p, nflush - before, chg); }
        before = nflush;
        apply(&room); total += chg;
        if (nflush - before != (unsigned)chg) { bad++; printf("room %d: flushes %u, state changes %d\n", p, nflush - before, chg); }
    }
    unsigned before = nflush;
    apply(&room); /* a repeat of the same state */
    if (nflush - before != 0) { bad++; printf("repeat: flushes %u, want 0\n", nflush - before); }
    printf("windows6 flushes %u, state changes %d, mismatches %d\n", nflush, total, bad);
    if (bad) { printf("windows6 FAIL %d\n", bad); return 1; }
    printf("windows6 ok\n");
    return 0;
}
EOT
F="-m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
sh 3ds/tools/hostlink.sh $F -o $T/w6_t $T/w6_h.c -lm || { echo "windows6 FAIL build"; exit 1; }
$T/w6_t || { echo "windows6 FAIL"; exit 1; }
# the seed: the compare of pm_gpu_set_render removed (a repeat state flushes): the test must fail
sed '/if (zcmp == gs.r_zcmp/d' $T/w6_h.c > $T/w6_seed.c
cmp -s $T/w6_seed.c $T/w6_h.c && { echo "windows6 seed not made"; exit 1; }
sh 3ds/tools/hostlink.sh $F -o $T/w6_seed $T/w6_seed.c -lm || { echo "windows6 seed build FAIL"; exit 1; }
if $T/w6_seed > /dev/null; then echo "windows6 FAIL: the seeded fault passed"; exit 1; fi
echo "windows6 seed ok"
