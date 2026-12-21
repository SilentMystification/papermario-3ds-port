#!/bin/sh
# HOSTTIER: fast
# STREAM3: resident ROM segments (3ds/src/pm_romseg.c) with the hot ranges (3ds/src/rom_hot.h) and the block cache: a random walk
# reads the file bytes, hot ranges are never read from SD. Budgets: N3DS, 64 MB, 48 MB, and one too small for the hot set.
set -e
F="-m32 -w -fno-pie -fsigned-char -fno-strict-aliasing -fno-builtin -I 3ds/src"
T=/tmp/resident_romseg_$$
gcc $F -o $T 3ds/tests/resident/romseg_test.c 3ds/src/pm_romseg.c 3ds/src/pm_romcache.c
$T
rm -f $T
