#!/bin/sh
# HOSTTIER: fast
# BUDGET5: runtime cache sizes (3ds/src/pm_cachecap.h): sizes never below the old values, total under heap minus floor, for the three heap sizes.
set -e
F="-m32 -w -fno-pie -fsigned-char -fno-strict-aliasing -fno-builtin -I 3ds/src"
T=/tmp/cachecap_$$
gcc $F -o $T 3ds/tests/cachecap/cachecap_test.c
$T
rm -f $T
