#!/bin/sh
# SRMAP1: the stereo replay range mapping (3ds/src/nd_srmap.h, a block moves as one range). The table must pass.
gcc -m32 -Wall -Wextra -Werror -I 3ds/src -o /tmp/srmap1_t 3ds/tools/srmap_test.c || exit 1
/tmp/srmap1_t || exit 1
