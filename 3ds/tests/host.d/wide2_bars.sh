#!/bin/sh
# HOSTTIER: fast
# WIDE2E, FSFRONT: the intro side bars (3ds/include/pm_intro_bars.h) and the WIDEVP table (pm_vpwide.h) by
# 3ds/tests/wide2/bars_test.c. Prints `wide2 ok 11`.
# Seeded faults (each must print `wide2 FAIL`): 1 the left edge -26 made -25 (bar covers 3D column 15); 2 the Fullscreen right
# edge 345 changed to 344 (bar covers 3D column 384); 3 the bar gate `intro_mode ? 1 : 0` made `1` (bars in every mode).
F="-w -I 3ds/include"
N=/tmp/wide2; rm -rf $N; mkdir -p $N/seed1 $N/seed2 $N/seed3
sh 3ds/tools/hostlink.sh $F -o $N/t 3ds/tests/wide2/bars_test.c || { echo "wide2 FAIL build"; exit 1; }
$N/t || exit 1
sed 's/\*lx1 = PM_INTRO_VP_X0 \* 5 \/ 4 - 40 - 1;/*lx1 = PM_INTRO_VP_X0 * 5 \/ 4 - 40;/' 3ds/include/pm_intro_bars.h > $N/seed1/pm_intro_bars.h
cmp -s $N/seed1/pm_intro_bars.h 3ds/include/pm_intro_bars.h && { echo "wide2 seed 1 not made"; exit 1; }
sh 3ds/tools/hostlink.sh -w -I $N/seed1 -I 3ds/include -o $N/seed1_t 3ds/tests/wide2/bars_test.c || { echo "wide2 FAIL seed 1 build"; exit 1; }
case "$($N/seed1_t | head -1)" in "wide2 FAIL"*) ;; *) echo "wide2 seed 1 not seen"; exit 1;; esac
sed 's/PM_INTRO_VP_X1 \* 5 \/ 4 - 40;/PM_INTRO_VP_X1 * 5 \/ 4 - 41;/' 3ds/include/pm_intro_bars.h > $N/seed2/pm_intro_bars.h
cmp -s $N/seed2/pm_intro_bars.h 3ds/include/pm_intro_bars.h && { echo "wide2 seed 2 not made"; exit 1; }
sh 3ds/tools/hostlink.sh -w -I $N/seed2 -I 3ds/include -o $N/seed2_t 3ds/tests/wide2/bars_test.c || { echo "wide2 FAIL seed 2 build"; exit 1; }
case "$($N/seed2_t | head -1)" in "wide2 FAIL"*) ;; *) echo "wide2 seed 2 not seen"; exit 1;; esac
sed 's/return intro_mode ? 1 : 0;/return 1;/' 3ds/include/pm_intro_bars.h > $N/seed3/pm_intro_bars.h
cmp -s $N/seed3/pm_intro_bars.h 3ds/include/pm_intro_bars.h && { echo "wide2 seed 3 not made"; exit 1; }
sh 3ds/tools/hostlink.sh -w -I $N/seed3 -I 3ds/include -o $N/seed3_t 3ds/tests/wide2/bars_test.c || { echo "wide2 FAIL seed 3 build"; exit 1; }
case "$($N/seed3_t | head -1)" in "wide2 FAIL"*) ;; *) echo "wide2 seed 3 not seen"; exit 1;; esac
