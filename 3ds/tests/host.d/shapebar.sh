#!/bin/sh
# HOSTTIER: fast
# SETUP2: the setup progress math (3ds/src/pm_setup_bar.c): the byte weighted permille, the ETA, the text bar and the time text. Prints "shapebar ok".
# Runs in the nd_host_test.sh docker block (cwd /work, gcc -m32, set -e).
FL="-DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
FP="-msse2 -mfpmath=sse -ffp-contract=off"
sb=/tmp/shapebar
rm -rf $sb
mkdir -p $sb
sh 3ds/tools/hostlink.sh -m32 -O2 -Wall -Wextra $FP $FL -o $sb/test 3ds/tests/host.d/shapebar/shapebar_test.c 3ds/src/pm_setup_bar.c || exit 1
$sb/test || exit 1
