#!/bin/sh
# HOSTTIER: fast
# STREAM4: neighbour warm of the block cache (3ds/src/pm_romcache.c rc_protect, rc_warm) on the real exit graph and the per-map ROM asset ranges.
set -e
F="-m32 -w -fno-pie -fsigned-char -fno-strict-aliasing -fno-builtin -I 3ds/src -I 3ds/tests/resident"
T=/tmp/resident_romwarm_$$
gcc $F -o $T 3ds/tests/resident/romwarm_test.c 3ds/tests/resident/pm_map_graph_tab.c 3ds/src/pm_resident.c 3ds/src/pm_romcache.c
$T 3ds/tests/resident/rom_map_ranges.tsv
rm -f $T
