#!/bin/sh
# HOSTTIER: fast
# CULL9 task 2: a rotated ancestor and pooled shaken bushes pair each object with its own previous matrix only (3ds/tools/pm_interp_rot_test.c). Seeded fault -DROT_SEED_FAULT must FAIL.
F="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -msse2 -mfpmath=sse -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p build3ds/out
sh 3ds/tools/hostlink.sh $F -o build3ds/out/interp_rot_bin 3ds/tools/pm_interp_rot_test.c 3ds/src/pm_interp.c || { echo "interp_rot FAIL build"; exit 1; }
build3ds/out/interp_rot_bin || exit 1
sh 3ds/tools/hostlink.sh $F -DROT_SEED_FAULT -o build3ds/out/interp_rot_seed 3ds/tools/pm_interp_rot_test.c 3ds/src/pm_interp.c || { echo "interp_rot FAIL seed build"; exit 1; }
if build3ds/out/interp_rot_seed; then echo "FAIL interp_rot seeded fault passed"; exit 1; fi
