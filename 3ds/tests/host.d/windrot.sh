#!/bin/sh
# HOSTTIER: fast
# CULL5: the picked cull mode keeps a triangle exactly when its front side faces the camera (rotation Y and Z, scale signs, distances 400 to 5, eye offset, post sign, batch reversal).
set -e
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I 3ds/include -I 3ds/stub_include -I include -I ver/us/build/include -o /tmp/windrot_test 3ds/tools/nd_windrot_test.c
/tmp/windrot_test
