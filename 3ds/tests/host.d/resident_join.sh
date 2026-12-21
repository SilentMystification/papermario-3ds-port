#!/bin/sh
# HOSTTIER: fast
# BUDGET4: every game map id (generated from src/world/world.c, 3ds/tests/resident/pm_map_join_tab.c) is one node of the residency graph.
set -e
F="-m32 -w -fno-pie -fsigned-char -fno-strict-aliasing -fno-builtin -I 3ds/src"
T=/tmp/resident_join_$$
gcc $F -o $T 3ds/tests/resident/join_test.c 3ds/src/pm_resident.c 3ds/tests/resident/pm_map_graph_tab.c 3ds/tests/resident/pm_map_join_tab.c
$T
rm -f $T
