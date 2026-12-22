#!/bin/sh
# HOSTTIER: fast
# CULL6: the game-side model box cull (pm_box_culled) never removes a box with a sample point inside the clip volume (old corner rule counted for reference).
set -e
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I 3ds/include -I 3ds/stub_include -I include -I ver/us/build/include -o /tmp/modelcull_test 3ds/tools/nd_modelcull_test.c
/tmp/modelcull_test
