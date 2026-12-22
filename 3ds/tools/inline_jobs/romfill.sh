#!/bin/sh
# FAST1 INLPAR: job romfill of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 52.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/pmrf 3ds/tools/pm_romfill_test.c 3ds/src/pm_romfill.c && /tmp/pmrf || { echo "FAIL pm_romfill test"; fail=1; }
[ "$fail" = 0 ]
