#!/bin/sh
# FAST1 INLPAR: job tkd of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 43,44.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  gcc -m32 -Wall -Wextra -Werror -I 3ds/src -o /tmp/tkd 3ds/tools/pm_tex_key_test.c
  /tmp/tkd
[ "$fail" = 0 ]
