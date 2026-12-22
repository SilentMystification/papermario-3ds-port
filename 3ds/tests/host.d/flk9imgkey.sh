#!/bin/sh
# HOSTTIER: fast
# FLK9: the image draw key keeps the raster of an unowned image (two icons of one call site and size pair with their own partner). Control: raster 0 for all (must fail).
F="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p build3ds/out
sh 3ds/tools/hostlink.sh $F -o build3ds/out/flk9_imgkey_bin 3ds/tools/flk9_imgkey_test.c 3ds/src/pm_interp.c || { echo "flk9imgkey FAIL build"; exit 1; }
build3ds/out/flk9_imgkey_bin || exit 1
sh 3ds/tools/hostlink.sh $F -DFLK9_CONTROL -o build3ds/out/flk9_imgkey_ctl 3ds/tools/flk9_imgkey_test.c 3ds/src/pm_interp.c || { echo "flk9imgkey FAIL control build"; exit 1; }
if build3ds/out/flk9_imgkey_ctl; then echo "flk9imgkey FAIL control passed"; exit 1; fi
echo "flk9imgkey ok (control fails)"
