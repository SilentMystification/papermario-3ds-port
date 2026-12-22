#!/bin/sh
# HOSTTIER: fast
# CULL7: the GPU user clip states (include/pm_clipmode.h): four data words, the off state clears the enable, the z 0.95 and z 0.8 planes cut inside the near plane (3ds/tools/nd_clipmode_test.c).
set -e
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I 3ds/include -I 3ds/stub_include -I include -I ver/us/build/include -o /tmp/clipmode_test 3ds/tools/nd_clipmode_test.c
/tmp/clipmode_test
