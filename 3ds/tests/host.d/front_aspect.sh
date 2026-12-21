#!/bin/sh
# HOSTTIER: fast
# FSFRONT: the aspect flags of each mode (3ds/include/pm_front_aspect.h) by 3ds/tests/front/front_test.c. Prints `front ok 110`.
# Seeded faults (each must print `front FAIL`): 1 the demo rule dropped (demo_active ignored); 2 the intro removed from the front
# modes; 3 the Widescreen wide flag forced to 0 for the user setting.
F="-w -I 3ds/include"
N=build3ds/out/front_seed; rm -rf $N; mkdir -p $N/seed1 $N/seed2 $N/seed3
sh 3ds/tools/hostlink.sh $F -o $N/t 3ds/tests/front/front_test.c || { echo "front FAIL build"; exit 1; }
$N/t || exit 1
sed 's/if (demo_active || pm_front_mode/if (pm_front_mode/' 3ds/include/pm_front_aspect.h > $N/seed1/pm_front_aspect.h
cmp -s $N/seed1/pm_front_aspect.h 3ds/include/pm_front_aspect.h && { echo "front seed 1 not made"; exit 1; }
sh 3ds/tools/hostlink.sh -w -I $N/seed1 -I 3ds/include -o $N/seed1_t 3ds/tests/front/front_test.c || { echo "front FAIL seed 1 build"; exit 1; }
case "$($N/seed1_t | head -1)" in "front FAIL"*) ;; *) echo "front seed 1 not seen"; exit 1;; esac
sed 's/mode == PM_FA_INTRO ||/0 ||/' 3ds/include/pm_front_aspect.h > $N/seed2/pm_front_aspect.h
cmp -s $N/seed2/pm_front_aspect.h 3ds/include/pm_front_aspect.h && { echo "front seed 2 not made"; exit 1; }
sh 3ds/tools/hostlink.sh -w -I $N/seed2 -I 3ds/include -o $N/seed2_t 3ds/tests/front/front_test.c || { echo "front FAIL seed 2 build"; exit 1; }
case "$($N/seed2_t | head -1)" in "front FAIL"*) ;; *) echo "front seed 2 not seen"; exit 1;; esac
sed 's/\*wide = wide_cfg ? 1 : 0;/*wide = 0;/' 3ds/include/pm_front_aspect.h > $N/seed3/pm_front_aspect.h
cmp -s $N/seed3/pm_front_aspect.h 3ds/include/pm_front_aspect.h && { echo "front seed 3 not made"; exit 1; }
sh 3ds/tools/hostlink.sh -w -I $N/seed3 -I 3ds/include -o $N/seed3_t 3ds/tests/front/front_test.c || { echo "front FAIL seed 3 build"; exit 1; }
case "$($N/seed3_t | head -1)" in "front FAIL"*) ;; *) echo "front seed 3 not seen"; exit 1;; esac
echo "front ok 110"
