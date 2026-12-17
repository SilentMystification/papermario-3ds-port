#!/bin/sh
# WIDE2: the intro side bars (3ds/include/pm_intro_bars.h) by 3ds/tests/wide2/bars_test.c. Prints `wide2 ok 6`.
# Seeded fault: the right bar start 320 changed to 319 (the bar would cover column 359 of the 4:3 window) must print `wide2 FAIL`.
F="-w -I 3ds/include"
N=/tmp/wide2; rm -rf $N; mkdir -p $N/seed
gcc $F -o $N/t 3ds/tests/wide2/bars_test.c || { echo "wide2 FAIL build"; exit 1; }
$N/t || exit 1
sed 's/#define PM_BAR_R0 320/#define PM_BAR_R0 319/' 3ds/include/pm_intro_bars.h > $N/seed/pm_intro_bars.h
cmp -s $N/seed/pm_intro_bars.h 3ds/include/pm_intro_bars.h && { echo "wide2 seeded fault not made"; exit 1; }
gcc -w -I $N/seed -I 3ds/include -o $N/seed_t 3ds/tests/wide2/bars_test.c || { echo "wide2 FAIL seed build"; exit 1; }
case "$($N/seed_t | head -1)" in "wide2 FAIL"*) ;; *) echo "wide2 seeded fault not seen"; exit 1;; esac
# seed 2: the mode gate `wout && intro_mode` made `||` must fail (bars in every mode)
sed 's/(wout \&\& intro_mode)/(wout || intro_mode)/' 3ds/include/pm_intro_bars.h > $N/seed/pm_intro_bars.h
cmp -s $N/seed/pm_intro_bars.h 3ds/include/pm_intro_bars.h && { echo "wide2 seed 2 not made"; exit 1; }
gcc -w -I $N/seed -I 3ds/include -o $N/seed2_t 3ds/tests/wide2/bars_test.c || { echo "wide2 FAIL seed 2 build"; exit 1; }
case "$($N/seed2_t | head -1)" in "wide2 FAIL"*) ;; *) echo "wide2 seed 2 not seen"; exit 1;; esac
