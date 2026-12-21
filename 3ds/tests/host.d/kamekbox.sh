#!/bin/sh
# HOSTTIER: fast
# KAMEKBOX: the pipeline state entries of src/effects/lightning.c match the lists they stand for (3ds/tools/nd_lightning_test.c).
# Prints "lightning ok ..." or "FAIL lightning: ...".
FL="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
sh 3ds/tools/hostlink.sh $FL -o /tmp/ndlt 3ds/tools/nd_lightning_test.c /tmp/ndcomb.o -lm || exit 1
/tmp/ndlt || exit 1
