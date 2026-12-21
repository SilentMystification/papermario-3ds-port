#!/bin/sh
# HOSTTIER: fast
# QUIZMO2: the Quizmo mark (quizmo_answer.c) sits at a fixed N64 screen place. In the wide view the 3D content is 6 / 5 of its N64
# size about the centre (cam_main.c pm_wide_n64_pt). The function is extracted from src/cam_main.c (the real code). Prints `quizmo2 ok`.
# Seeded fault: the factor `* 6 / 5` becomes `* 5 / 4`; it must print FAIL.
N=/tmp/quizmo2; rm -rf $N; mkdir -p $N
tr -d '\r' < src/cam_main.c > $N/cam.txt
{
  printf 'typedef int s32;\ntypedef struct { int dummy; } Camera;\n#include <stdio.h>\nstatic int wide_flag;\n'
  printf 's32 pm_wide_cam(Camera* c) { (void)c; return wide_flag; }\n'
  awk '/^s32 pm_wide_n64_pt/ {on=1} on {print} on && /^}/ {on=0; exit}' $N/cam.txt
} > $N/new.c
grep -q "^s32 pm_wide_n64_pt" $N/new.c && grep -q "\* 6 / 5" $N/new.c || { echo "quizmo2 FAIL extract"; exit 1; }
cat >> $N/new.c <<'EOT'
int main(void) {
    Camera cam;
    int ok = 1;
    wide_flag = 0;
    if (pm_wide_n64_pt(&cam, 512, 640) != 512) ok = 0;
    if (pm_wide_n64_pt(&cam, 304, 480) != 304) ok = 0;
    wide_flag = 1;
    if (pm_wide_n64_pt(&cam, 512, 640) != 487) ok = 0;
    if (pm_wide_n64_pt(&cam, 768, 640) != 793) ok = 0;
    if (pm_wide_n64_pt(&cam, 304, 480) != 269) ok = 0;
    if (pm_wide_n64_pt(&cam, 560, 480) != 576) ok = 0;
    printf(ok ? "quizmo2 ok\n" : "quizmo2 FAIL wide\n");
    return !ok;
}
EOT
sed 's/\* 6 \/ 5/* 5 \/ 4/' $N/new.c > $N/seed1.c
cmp -s $N/seed1.c $N/new.c && { echo "quizmo2 seed1 not made"; exit 1; }
sh 3ds/tools/hostlink.sh -m32 -w -o $N/seed1 $N/seed1.c || { echo "quizmo2 FAIL seed1 build"; exit 1; }
got=$($N/seed1 | head -1)
case "$got" in "quizmo2 FAIL"*) ;; *) echo "quizmo2 seed1 fault not seen: [$got]"; exit 1;; esac
sh 3ds/tools/hostlink.sh -m32 -w -o $N/t $N/new.c || { echo "quizmo2 FAIL build"; exit 1; }
$N/t || exit 1
