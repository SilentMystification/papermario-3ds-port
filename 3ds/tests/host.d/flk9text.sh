#!/bin/sh
# HOSTTIER: fast
# FLK9: the item select row: the text of a row moves with its icon (interp leaf, text anchor). Control: no text anchor (current code, must fail).
F="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p build3ds/out
sh 3ds/tools/hostlink.sh $F -DFLK9_TEXT_ANCHOR -o build3ds/out/flk9_text_bin 3ds/tools/flk9_text_test.c 3ds/src/pm_interp.c || { echo "flk9text FAIL build"; exit 1; }
build3ds/out/flk9_text_bin || { echo "flk9text FAIL: the fixed path is bad"; exit 1; }
sh 3ds/tools/hostlink.sh $F -o build3ds/out/flk9_text_ctl 3ds/tools/flk9_text_test.c 3ds/src/pm_interp.c || { echo "flk9text FAIL control build"; exit 1; }
if build3ds/out/flk9_text_ctl; then echo "flk9text FAIL control passed"; exit 1; fi
echo "flk9text ok (control fails)"
