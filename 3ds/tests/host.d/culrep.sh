#!/bin/sh
# HOSTTIER: fast
# CULL9: the culrep counters and log line format (3ds/src/nd_culrep.c, 3ds/tools/nd_culrep_test.c). Prints `culrep ok`. Seeded fault: the build with -DCULREP_SEED_FAULT must FAIL.
set -e
FL="-m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I 3ds/include -I 3ds/stub_include -I include -I ver/us/build/include"
sh 3ds/tools/hostlink.sh $FL -o /tmp/culrep_test 3ds/tools/nd_culrep_test.c 3ds/src/nd_culrep.c
/tmp/culrep_test
sh 3ds/tools/hostlink.sh $FL -DCULREP_SEED_FAULT -o /tmp/culrep_seed 3ds/tools/nd_culrep_test.c 3ds/src/nd_culrep.c
if /tmp/culrep_seed; then echo "FAIL culrep seeded fault passed"; exit 1; fi
