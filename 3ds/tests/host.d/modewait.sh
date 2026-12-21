#!/bin/sh
# HOSTTIER: fast
# MODEWAIT (fixed /tmp paths: the unit runs in the container, HOSTTMP): pm_modewait.h (the walker wait rule at set_game_mode). The seeded fault must print its exact line.
mkdir -p /tmp/modewait_seed
seed() {
    sed "$1" 3ds/include/pm_modewait.h > /tmp/modewait_seed/pm_modewait.h
    sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -I /tmp/modewait_seed -o /tmp/modewait_seed/t 3ds/tools/pm_modewait_test.c || exit 1
    got=$(/tmp/modewait_seed/t || true)
    if [ "$got" != "$2" ]; then echo "modewait seed FAIL: [$1] got [$got]"; exit 1; fi
}
seed 's/ || mode == PM_MW_END_FILE_SELECT//' 'modewait FAIL 2'
seed 's/w == pw \&\& //' 'modewait FAIL 4'
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -I 3ds/include -o /tmp/modewait_t 3ds/tools/pm_modewait_test.c && /tmp/modewait_t || exit 1
