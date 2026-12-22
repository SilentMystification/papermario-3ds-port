#!/bin/sh
# HOSTTIER: fast
# CULL7: the group box test (nd_box_out, mono and the stereo two-eye rule) with the real mim_11 support and gate boxes (354 to 33 units) at distances 400 to 5 never removes a box with a sample point inside the clip volume (3ds/tools/nd_cull7_test.c).
set -e
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I 3ds/include -I 3ds/stub_include -I include -I ver/us/build/include -o /tmp/cull7_box_test 3ds/tools/nd_cull7_test.c
/tmp/cull7_box_test
