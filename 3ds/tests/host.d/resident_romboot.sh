#!/bin/sh
# HOSTTIER: fast
# STREAM9: the ROM boot plan and the segment bound (3ds/src/pm_romseg.c rs_plan, rs_cache_slots, rs_block_cap, rs_cap): the emulator
# boot numbers (heap 62164 KB, rom_need 25747 KB) and the N3DS, 64 MB, 48 MB heaps; every case builds, the hot set is resident.
# No -m32: pm_romseg.h includes stdint.h, which the host multilib lacks.
set -e
T=/tmp/resident_romboot_$$
gcc -w -fsigned-char -fno-strict-aliasing -I 3ds/src -o $T 3ds/tests/resident/romboot_test.c 3ds/src/pm_romseg.c
$T
rm -f $T
