#!/bin/sh
# HOSTTIER: fast
# GREYSTEREO: the Select menu grey pass (3ds/include/pm_grey.h) by 3ds/tests/grey/grey_test.c. Prints `grey ok 6`.
# Seeded faults (each must print `grey FAIL`): 1 the right eye left out of a stereo frame; 2 the luma coefficient 77 made 78.
F="-w -I 3ds/include"
N=/tmp/grey; rm -rf $N; mkdir -p $N/seed1 $N/seed2
sh 3ds/tools/hostlink.sh $F -o $N/t 3ds/tests/grey/grey_test.c || { echo "grey FAIL build"; exit 1; }
$N/t || exit 1
sed 's/if (stereo \&\& right)/if (0 \&\& right)/' 3ds/include/pm_grey.h > $N/seed1/pm_grey.h
cmp -s $N/seed1/pm_grey.h 3ds/include/pm_grey.h && { echo "grey seed 1 not made"; exit 1; }
sh 3ds/tools/hostlink.sh -w -I $N/seed1 -I 3ds/include -o $N/seed1_t 3ds/tests/grey/grey_test.c || { echo "grey FAIL seed 1 build"; exit 1; }
case "$($N/seed1_t | head -1)" in "grey FAIL"*) ;; *) echo "grey seed 1 not seen"; exit 1;; esac
sed 's/(77u \* fb/(78u * fb/' 3ds/include/pm_grey.h > $N/seed2/pm_grey.h
cmp -s $N/seed2/pm_grey.h 3ds/include/pm_grey.h && { echo "grey seed 2 not made"; exit 1; }
sh 3ds/tools/hostlink.sh -w -I $N/seed2 -I 3ds/include -o $N/seed2_t 3ds/tests/grey/grey_test.c || { echo "grey FAIL seed 2 build"; exit 1; }
case "$($N/seed2_t | head -1)" in "grey FAIL"*) ;; *) echo "grey seed 2 not seen"; exit 1;; esac
