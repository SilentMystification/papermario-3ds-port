#!/bin/sh
# HOSTTIER: fast
# CULL7: the XLU surface render mode (RENDER_MODE_SURFACE_XLU_LAYER1 device entry, flo_24 water squares) reads Z_CMP on, Z_UPD off, blend on (3ds/tools/nd_xlurm_test.c).
set -e
F="-m32 -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -w -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
S="3ds/tools/nd_xlurm_test.c 3ds/src/nd_snap_in.c 3ds/src/nd_decide.c 3ds/src/nd_psokey.c 3ds/src/nd_tmpl.c 3ds/src/pm_comb.c"
gcc $F -o /tmp/ndxlurm $S -lm
/tmp/ndxlurm
