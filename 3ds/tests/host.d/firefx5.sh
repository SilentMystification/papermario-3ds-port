#!/bin/sh
# HOSTTIER: slow
# FIREFX5: host test of the kkj_27 candle pre list (nd_r11_state). Prints "firefx5 r11 ok nmo 10", or fails.
# First a seeded fault (nd_model.c copy without the TEXTURE case) must refuse the list; then the real link must accept it.
FP="-msse2 -mfpmath=sse -ffp-contract=off"
FL="-m32 -Wall -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
RO=/tmp
LIBS="3ds/tools/nd_xf_link_stub.c 3ds/src/nd_xf.c 3ds/src/nd_rec.c 3ds/src/nd_snap_in.c 3ds/tools/nd_gx_host.c 3ds/src/nd_ds.c 3ds/src/nd_model.c 3ds/tools/nd_op.c 3ds/src/nd_mtx.c 3ds/src/nd_tmpl.c 3ds/src/nd_texwin.c 3ds/tools/nd_host_stub.c $RO/ndcomb.o $RO/ndcombs.c $RO/ndlogs.c -lm"
sed '/FIREFX5: the walker ran it/d' 3ds/src/nd_model.c > /tmp/nd_model_f5.c
LIBS_SEED=$(echo "$LIBS" | sed 's# 3ds/src/nd_model.c # /tmp/nd_model_f5.c #')
sh 3ds/tools/hostlink.sh $FL $FP -o /tmp/firefx5_seed 3ds/tools/nd_r11_test.c $LIBS_SEED || exit 1
got=$(/tmp/firefx5_seed seed) || { echo "firefx5 seeded fault not seen"; exit 1; }
if [ "$got" != "firefx5 seeded fault seen" ]; then echo "firefx5 seeded fault not seen"; exit 1; fi
sh 3ds/tools/hostlink.sh $FL $FP -o /tmp/firefx5 3ds/tools/nd_r11_test.c $LIBS || exit 1
/tmp/firefx5 || exit 1
