#!/bin/sh
# FAST1 INLPAR: job gtab of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 91,92,93,94,95.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  # S7CONV: the gfx table tool and the host compare of its tables (nd_gtab_test.c: old list reader against the tables)
  # HSDEP: /tmp/gconv and nd_gfx_tab.o are made before the units (see the start of this container)
  gcc -m32 -Wall -Wextra -Werror -DND_SCOMP_HOST -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/ndgt 3ds/tools/nd_gtab_test.c 3ds/src/nd_gtab.c 3ds/src/nd_scomp.c /tmp/gconv/nd_gfx_tab.o /tmp/gconv/gconv_in.o -Wl,--gc-sections
  /tmp/ndgt
[ "$fail" = 0 ]
