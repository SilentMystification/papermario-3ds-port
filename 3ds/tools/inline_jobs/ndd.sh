#!/bin/sh
# FAST1 INLPAR: job ndd of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 6,8.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  gcc -m32 -Wall -Wextra -o /tmp/ndd 3ds/tools/nd_host_decode_test.c 2>&1 | grep -v "^$" || true
  /tmp/ndd
[ "$fail" = 0 ]
