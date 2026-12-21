#!/bin/sh
# HOSTTIER: fast
# KAMEKLAG: the plan cache misses once per new key; a repeat of the recorded inputs misses 0 times; dblend is a key bit of combine 8 only (3ds/tools/nd_tmplmiss_test.c).
set -e
F="-m32 -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -w -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
S="3ds/tools/nd_tmplmiss_test.c 3ds/src/nd_snap_in.c 3ds/src/nd_decide.c 3ds/src/nd_psokey.c 3ds/src/nd_tmpl.c 3ds/src/pm_comb.c"
gcc $F -o build3ds/out/ndtmplmiss $S -lm
build3ds/out/ndtmplmiss
