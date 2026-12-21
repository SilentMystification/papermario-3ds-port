#!/bin/sh
# HOSTTIER: fast
# BUDGET1: residency planner (3ds/src/pm_resident.c) on the generated map graph (3ds/tests/resident/pm_map_graph_tab.c).
# N3DS evicts nothing; 48 MB and 64 MB keep the current map and its neighbours resident and report the streamed items.
set -e
F="-m32 -w -fno-pie -fsigned-char -fno-strict-aliasing -fno-builtin -I 3ds/src"
T=/tmp/resident_$$
gcc $F -o $T 3ds/tests/resident/resident_test.c 3ds/src/pm_resident.c 3ds/tests/resident/pm_map_graph_tab.c
$T
rm -f $T
