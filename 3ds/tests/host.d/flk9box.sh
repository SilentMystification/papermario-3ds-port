#!/bin/sh
# HOSTTIER: fast
# FLK9: window backgrounds keep their own partner (own key per window). Control -DFLK9_BOX_SITE (the site key shared by the windows) must fail.
F="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p build3ds/out
sh 3ds/tools/hostlink.sh $F -o build3ds/out/flk9_box_bin 3ds/tools/flk9_box_test.c 3ds/src/pm_interp.c || { echo "flk9box FAIL build"; exit 1; }
build3ds/out/flk9_box_bin || { echo "flk9box FAIL: own-key path bad"; exit 1; }
sh 3ds/tools/hostlink.sh $F -DFLK9_BOX_SITE -o build3ds/out/flk9_box_ctl 3ds/tools/flk9_box_test.c 3ds/src/pm_interp.c || { echo "flk9box FAIL control build"; exit 1; }
if build3ds/out/flk9_box_ctl; then echo "flk9box FAIL control passed"; exit 1; fi
echo "flk9box ok (control fails)"
