#!/bin/sh
# HOSTTIER: fast
# BUDGET6: the game image tables (3ds/src/pm_map_tab.c, pm_map_join_tab.c) equal the host tables (3ds/tests/resident/).
set -e
F="-m32 -w -fno-pie -fsigned-char -fno-strict-aliasing -fno-builtin -I 3ds/src"
T=/tmp/resident_gt_$$
gcc $F -o $T 3ds/tests/resident/game_tables_test.c 3ds/tests/resident/pm_map_graph_tab.c 3ds/tests/resident/pm_map_join_tab.c 3ds/src/pm_resident.c
$T
rm -f $T
