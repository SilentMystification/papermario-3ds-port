#!/bin/sh
# HOSTTIER: fast
# SHAPEPICK (ASSETS11): the boot choice of the shape folder and the setup decision (pm_shape_pick.h): lite and full, current and missing or stale data.
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/shapepick_t 3ds/tools/shapepick_test.c || exit 1
/tmp/shapepick_t || exit 1
