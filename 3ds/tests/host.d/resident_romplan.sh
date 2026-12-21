#!/bin/sh
# HOSTTIER: fast
# STREAM1: boot plan of the ROM and the audio on the census sizes (N3DS, 64 MB, 48 MB) and the SD piece size rule (pm_resident.c).
set -e
F="-m32 -w -fno-pie -fsigned-char -fno-strict-aliasing -fno-builtin -I 3ds/src"
T=/tmp/resident_romplan_$$
gcc $F -o $T 3ds/tests/resident/romplan_test.c 3ds/src/pm_resident.c
$T
rm -f $T
