#!/bin/sh
# HOSTTIER: fast
# CULL4, FLK9: the CPU cull switch pm_cpu_cull (boot 0: GPU culls). Cull on: the same reject and box result as before; off: no triangle rejected, no box out.
set -e
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I 3ds/include -I 3ds/stub_include -I include -I ver/us/build/include -o /tmp/culloff_test 3ds/tools/nd_culloff_test.c
/tmp/culloff_test
