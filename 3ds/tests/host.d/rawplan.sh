#!/bin/sh
# HOSTTIER: fast
# CULL9 task 3: a raw batch with a missing pass A or zmark template is refused whole, never drawn without its pass (3ds/tools/nd_rawplan_test.c, 3ds/include/nd_rawplan.h). Seeded fault -DRAW_SEED_FAULT (old logic) must FAIL.
F="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I 3ds/include -I 3ds/stub_include -I include -I ver/us/build/include"
sh 3ds/tools/hostlink.sh $F -o /tmp/rawplan_test 3ds/tools/nd_rawplan_test.c || { echo "rawplan FAIL build"; exit 1; }
/tmp/rawplan_test || exit 1
sh 3ds/tools/hostlink.sh $F -DRAW_SEED_FAULT -o /tmp/rawplan_seed 3ds/tools/nd_rawplan_test.c || { echo "rawplan FAIL seed build"; exit 1; }
if /tmp/rawplan_seed >/dev/null; then echo "FAIL rawplan seeded fault passed"; exit 1; fi
