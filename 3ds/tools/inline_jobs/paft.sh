#!/bin/sh
# FAST1 INLPAR: job paft of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 46.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/paft 3ds/tools/pm_assetfmt_test.c && /tmp/paft || { echo "FAIL pm_assetfmt test"; fail=1; }
[ "$fail" = 0 ]
