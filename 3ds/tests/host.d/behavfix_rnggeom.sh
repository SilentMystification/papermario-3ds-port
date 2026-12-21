#!/bin/sh
# HOSTTIER: fast
# BEHAVFIX: lit shape groups are native draws.
set -e
sh 3ds/tools/hostlink.sh -m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I 3ds/include -I 3ds/stub_include -I include -I ver/us/build/include -o /tmp/bf_rnggeom 3ds/tools/nd_rnggeom_test.c
/tmp/bf_rnggeom
# the native range list uses this test, and it has no refusal of its own for lit groups
grep -q 'nd_rng_geom_ok(gg' 3ds/src/nd_shape.c
if grep -q 'gg & (G_LIGHTING' 3ds/src/nd_shape.c; then echo "rnggeom FAIL: nd_shape.c refuses lit groups"; exit 1; fi
