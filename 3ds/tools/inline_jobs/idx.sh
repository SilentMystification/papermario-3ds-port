#!/bin/sh
# FAST1 INLPAR: job idx of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 40,42.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/idxt 3ds/tools/pm_tex_idx_test.c
  /tmp/idxt
[ "$fail" = 0 ]
