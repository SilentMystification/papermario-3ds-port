#!/bin/sh
# HOSTTIER: fast
# FLK9C: msg frame quads keep their own partner (key = printer serial * 4096 + quad). Control -DFLK9_FRAME_OLD (serial + quad) must fail.
F="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p build3ds/out
sh 3ds/tools/hostlink.sh $F -o build3ds/out/flk9_frame_bin 3ds/tools/flk9_frame_test.c 3ds/src/pm_interp.c || { echo "flk9frame FAIL build"; exit 1; }
build3ds/out/flk9_frame_bin || { echo "flk9frame FAIL: own-key path bad"; exit 1; }
sh 3ds/tools/hostlink.sh $F -DFLK9_FRAME_OLD -o build3ds/out/flk9_frame_ctl 3ds/tools/flk9_frame_test.c 3ds/src/pm_interp.c || { echo "flk9frame FAIL control build"; exit 1; }
if build3ds/out/flk9_frame_ctl; then echo "flk9frame FAIL control passed"; exit 1; fi
echo "flk9frame ok (control fails)"
