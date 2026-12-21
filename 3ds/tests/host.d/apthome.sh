#!/bin/sh
# HOSTTIER: fast
# APTHOME: the APT core 1 limit decision (3ds/include/pm_cpulim.h) over HOME, sleep, wake and exit spam sequences.
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/apthome 3ds/tools/apthome_test.c || { echo "FAIL apthome build"; exit 1; }
/tmp/apthome || { echo "FAIL apthome"; exit 1; }
