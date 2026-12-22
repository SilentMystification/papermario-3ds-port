#!/bin/sh
# FAST1 INLPAR: job ndst of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 10,12.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  gcc -m32 -Wall -c -o /tmp/ndst.o 3ds/tools/nd_host_stubs.c
  echo "stubs compile"
[ "$fail" = 0 ]
