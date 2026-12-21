#!/bin/sh
# HOSTTIER: fast
# FORESTFX: the group box test under the K view of an L frame (INTERPB1): a group out under L alone is drawn.
set -e
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I 3ds/include -I 3ds/stub_include -I include -I ver/us/build/include -o /tmp/kview_test 3ds/tools/nd_kview_test.c
/tmp/kview_test
grep -q 'nd_box_out_view' 3ds/src/nd_shape.c
