#!/bin/sh
# FAST1 INLPAR: job gbi of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 75,77.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  gcc -m32 -Wall -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -I 3ds/stub_include -I 3ds/tools -o /tmp/ndg 3ds/tools/nd_gbi_test.c 3ds/tools/nd_gbi_ref.c 3ds/src/nd_state.c 2>&1 | grep -E "error" && exit 1
  /tmp/ndg
[ "$fail" = 0 ]
