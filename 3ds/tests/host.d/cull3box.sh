#!/bin/sh
# HOSTTIER: fast
# CULL3: the group box test (nd_box_out) never removes a box with a sample point inside the full clip volume (distances 400 to 20, yaw, camera inside).
set -e
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I 3ds/include -I 3ds/stub_include -I include -I ver/us/build/include -o /tmp/cull3_box_test 3ds/tools/nd_cull3_test.c
/tmp/cull3_box_test
