#!/bin/sh
# HOSTTIER: fast
# SETUP6: the force switch file of the first-time setup (pm_setup_force.h): set, has, clear on a temp path.
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/setupforce_t 3ds/tools/setupforce_test.c || exit 1
/tmp/setupforce_t || exit 1
