#!/bin/sh
# FAST1 INLPAR: job romfind of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 54,55.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  gcc -Wall -Wextra -Werror -I 3ds/include -o /tmp/pmrfd 3ds/tools/pm_romfind_test.c 3ds/src/pm_romfind.c && /tmp/pmrfd || { echo "FAIL pm_romfind test"; fail=1; }
  python3 3ds/tools/romfill_gen.py --selftest || { echo "FAIL romfill_gen selftest"; fail=1; }
[ "$fail" = 0 ]
