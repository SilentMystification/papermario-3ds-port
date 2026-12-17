#!/bin/sh
# WIDE2: the intro side bars (3ds/include/pm_intro_bars.h) by 3ds/tests/wide2/bars_test.c. Prints `wide2 ok 10`.
# Seeded faults (each must print `wide2 FAIL`): 1 the Fullscreen right edge 345 changed to 344 (the bar covers 3D column 384);
# 2 the mode gate `wout && intro_mode` made `||` (bars in every mode).
F="-w -I 3ds/include"
N=/tmp/wide2; rm -rf $N; mkdir -p $N/seed $N/seed2
gcc $F -o $N/t 3ds/tests/wide2/bars_test.c || { echo "wide2 FAIL build"; exit 1; }
$N/t || exit 1
sed 's/PM_INTRO_VP_X1 \* 5 \/ 4 - 40;/PM_INTRO_VP_X1 * 5 \/ 4 - 41;/' 3ds/include/pm_intro_bars.h > $N/seed/pm_intro_bars.h
cmp -s $N/seed/pm_intro_bars.h 3ds/include/pm_intro_bars.h && { echo "wide2 seed 1 not made"; exit 1; }
gcc -w -I $N/seed -I 3ds/include -o $N/seed_t 3ds/tests/wide2/bars_test.c || { echo "wide2 FAIL seed build"; exit 1; }
case "$($N/seed_t | head -1)" in "wide2 FAIL"*) ;; *) echo "wide2 seed 1 not seen"; exit 1;; esac
sed 's/(wout \&\& intro_mode)/(wout || intro_mode)/' 3ds/include/pm_intro_bars.h > $N/seed2/pm_intro_bars.h
cmp -s $N/seed2/pm_intro_bars.h 3ds/include/pm_intro_bars.h && { echo "wide2 seed 2 not made"; exit 1; }
gcc -w -I $N/seed2 -I 3ds/include -o $N/seed2_t 3ds/tests/wide2/bars_test.c || { echo "wide2 FAIL seed 2 build"; exit 1; }
case "$($N/seed2_t | head -1)" in "wide2 FAIL"*) ;; *) echo "wide2 seed 2 not seen"; exit 1;; esac
