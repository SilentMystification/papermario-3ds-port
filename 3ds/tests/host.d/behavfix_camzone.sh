#!/bin/sh
# HOSTTIER: fast
# BEHAVFIX: the real zone camera keeps the last zone view outside all camera zones.
set -e
F="-m32 -w -fno-pie -fsigned-char -fno-strict-aliasing -fno-builtin -ffunction-sections -fdata-sections -Dnullptr=NULL -DTARGET_3DS -DVERSION_US -DVERSION=us -DF3DEX_GBI_2 -D_LANGUAGE_C -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I 3ds/include -I 3ds/stub_include -I include -I src -I assets/us -I ver/us/build/include"
gcc $F -c -o /tmp/bf_camzone.o src/cam_mode_zone_interp.c
sh 3ds/tools/hostlink.sh $F -static -no-pie -o /tmp/bf_camzone 3ds/tools/nd_camzone_test.c /tmp/bf_camzone.o -lm -Wl,--allow-multiple-definition
/tmp/bf_camzone
