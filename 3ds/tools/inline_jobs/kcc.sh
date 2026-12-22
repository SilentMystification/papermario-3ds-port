#!/bin/sh
# FAST1 INLPAR: job kcc of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 103,105.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/kcc 3ds/tools/kccmd_test.c
  /tmp/kcc
[ "$fail" = 0 ]
