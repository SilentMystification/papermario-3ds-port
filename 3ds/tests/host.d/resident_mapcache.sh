#!/bin/sh
# HOSTTIER: fast
# BUDGET4: per-map cache store (3ds/src/pm_mapcache.c) on the real exit graph: held copies equal a fresh decode, budget holds.
set -e
F="-m32 -w -fno-pie -fsigned-char -fno-strict-aliasing -fno-builtin -I 3ds/src"
T=/tmp/resident_mc_$$
gcc $F -o $T 3ds/tests/resident/mapcache_test.c 3ds/src/pm_mapcache.c 3ds/src/pm_resident.c 3ds/tests/resident/pm_map_graph_tab.c
$T
rm -f $T
