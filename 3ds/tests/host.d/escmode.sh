#!/bin/sh
# HOSTTIER: fast
# ESCRESTART: host test of pm_escmode.h (START+SELECT modes). The dev build (PM_DEVKIT) has 4 modes, default Restart game; the release build has 3 modes, default Homebrew Menu.
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -DPM_DEVKIT=1 -I 3ds/include -o /tmp/escmode_dev 3ds/tools/pm_escmode_test.c || exit 1
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -I 3ds/include -o /tmp/escmode_rel 3ds/tools/pm_escmode_test.c || exit 1
got=$(/tmp/escmode_dev)
want='count 4 default 3
next 1 3 3 1
action 0 1 2
restart 3'
[ "$got" = "$want" ] || { echo "escmode FAIL dev: got [$got]"; exit 1; }
got=$(/tmp/escmode_rel)
want='count 3 default 0
next 1 0 2 1
action 0 1 2
restart 3'
[ "$got" = "$want" ] || { echo "escmode FAIL release: got [$got]"; exit 1; }
grep -q 'pm_esc_action(r - 1)' 3ds/src/pm_wdog.c || { echo "escmode FAIL: pm_esc_take does not use the action table"; exit 1; }
grep -q 'pm_esc_next(pm_opt.esc_mode, dir)' 3ds/src/pm_options.c || { echo "escmode FAIL: the Options row does not use the cycle"; exit 1; }
echo "escmode OK dev 4 modes, release 3 modes"
