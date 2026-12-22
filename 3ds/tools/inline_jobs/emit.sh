#!/bin/sh
# FAST1 INLPAR: job emit of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 71,73.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  gcc -m32 -Wall -Wextra -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/nde 3ds/tools/nd_emit_test.c 3ds/src/nd_emit.c 3ds/src/nd_tmpl.c /tmp/ndcomb.o -lm
  sh 3ds/tools/game_local.sh need 3ds/tests/ndref/ndref_*.bin && /tmp/nde 3ds/tests/ndref/ndref_*.bin
[ "$fail" = 0 ]
