#!/bin/sh
# HOSTTIER: fast
# CHAPW1: the chapter card's 2D title rect (pm_gpu_rect.c px) maps 1.25 x with the scene bracket open in wide (as the 3D stage does), and its scissor
# class (pm_gpu.c pm_scissor_ui) is 3D in that case. The two real lines are extracted from the sources. Prints `chapw1 ok`.
# Seeded faults: px with the Fullscreen-only term (pm_stretch) and the scissor without the bracket term must print FAIL.
N=/tmp/chapw1; rm -rf $N; mkdir -p $N
tr -d '\r' < 3ds/src/pm_gpu_rect.c > $N/rect.txt
tr -d '\r' < 3ds/src/pm_gpu.c > $N/gpu.txt
grep '^static float px(int x)' $N/rect.txt > $N/px.txt
grep '^int pm_scissor_ui(' $N/gpu.txt > $N/sc.txt
[ -s $N/px.txt ] && [ -s $N/sc.txt ] || { echo "chapw1 FAIL extract"; exit 1; }
sed 's/(pm_wout && nd_scene2d) ? 1.25f/(pm_stretch \&\& nd_scene2d) ? 1.25f/' $N/px.txt > $N/px_seed.txt
sed 's/ && !(wide && scn2d); }/; }/' $N/sc.txt > $N/sc_seed.txt
cmp -s $N/px.txt $N/px_seed.txt && { echo "chapw1 FAIL seed px"; exit 1; }
cmp -s $N/sc.txt $N/sc_seed.txt && { echo "chapw1 FAIL seed sc"; exit 1; }
for v in real seed; do
  if [ $v = real ]; then P=$N/px.txt; S=$N/sc.txt; else P=$N/px_seed.txt; S=$N/sc_seed.txt; fi
  {
cat <<'EOT'
#include <stdio.h>
static struct { int off_active; } gs;
static int pm_wout, pm_stretch, nd_scene2d;
EOT
cat $P
cat $S
cat <<'EOT'
static int fails = 0;
struct pxc { int wout, stretch, scn, x; float want; };
struct scc { int wout, draw3d, ortho, wide, scn, want; };
int main(void) {
    static const struct pxc pc[] = {
        { 1, 0, 1, 104, 130.f },  /* wide, bracket: 1.25 x */
        { 1, 0, 0, 104, 144.f },  /* wide, no bracket: 40 + x */
        { 0, 0, 0, 104, 144.f },  /* 4:3 */
        { 1, 1, 1, 104, 130.f },  /* Fullscreen (pm_wout 1), bracket: 1.25 x (unchanged) */
        { 1, 0, 1, -6, -7.5f },   /* wide, bracket, left of the frame */
    };
    static const struct scc sc[] = {
        { 1, 0, 0, 1, 1, 0 },     /* wide, 2D rect in the bracket: 3D scissor */
        { 1, 0, 0, 1, 0, 1 },     /* wide, 2D rect, no bracket: UI scissor */
        { 1, 1, 0, 1, 1, 0 },     /* wide, 3D batch */
        { 1, 0, 0, 0, 1, 1 },     /* Fullscreen: UI scissor (unchanged) */
        { 0, 0, 0, 0, 0, 0 },     /* 4:3: not wide, not UI */
    };
    for (unsigned i = 0; i < sizeof pc / sizeof pc[0]; i++) {
        pm_wout = pc[i].wout; pm_stretch = pc[i].stretch; nd_scene2d = pc[i].scn; gs.off_active = 0;
        if (px(pc[i].x) != pc[i].want) fails++;
    }
    for (unsigned i = 0; i < sizeof sc / sizeof sc[0]; i++) {
        if (pm_scissor_ui(sc[i].wout, sc[i].draw3d, sc[i].ortho, sc[i].wide, sc[i].scn) != sc[i].want) fails++;
    }
    printf(fails ? "chapw1 FAIL\n" : "chapw1 ok\n");
    return fails != 0;
}
EOT
  } > $N/$v.c
  sh 3ds/tools/hostlink.sh -m32 -w -o $N/$v $N/$v.c || { echo "chapw1 FAIL build $v"; exit 1; }
done
$N/real || exit 1
$N/seed >/dev/null && { echo "chapw1 seed not caught"; exit 1; }
exit 0
