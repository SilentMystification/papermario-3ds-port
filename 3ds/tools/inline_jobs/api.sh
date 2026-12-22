#!/bin/sh
# FAST1 INLPAR: job api of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 61,63.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/ndapi 3ds/tools/nd_api_test.c 3ds/src/nd_api.c
  /tmp/ndapi
[ "$fail" = 0 ]
