#!/bin/sh
# HOSTTIER: fast
# SBK1: nd_texw0 window of a T mask period longer than the loaded rows (3ds/tools/sbk1_texw_test.c). Prints "sbk1 texw ok".
FL="-m32 -Wall -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
sh 3ds/tools/hostlink.sh $FL -o /tmp/sbk1_texw 3ds/tools/sbk1_texw_test.c 3ds/src/nd_texwin.c || exit 1
/tmp/sbk1_texw || exit 1
