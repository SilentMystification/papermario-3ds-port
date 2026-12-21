#!/bin/sh
# HOSTTIER: fast
# DEVSTATE: host test of pm_devtext.h (the ctrdev line, the bottom screen rows 26 to 30) and its use in the game (pm_main.c, pm_gpu_ui.c).
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -I 3ds/include -o /tmp/devstate_test 3ds/tools/pm_devtext_test.c || exit 1
got=$(/tmp/devstate_test)
[ "$got" = "devstate OK ctrdev row 29" ] || { echo "devstate FAIL: got [$got]"; exit 1; }
grep -q 'pm_dev_text(out, n, st, dev_rc, ip, PM_DEV_PORT)' 3ds/src/pm_main.c || { echo "devstate FAIL: pm_dev_line does not use pm_dev_text"; exit 1; }
grep -q 'pm_dev_poll(); /\* DEVSTATE' 3ds/src/pm_main.c || { echo "devstate FAIL: the loop does not poll the ctrdev state"; exit 1; }
grep -q 'PM_BOT_DEV_ROW, dev)' 3ds/src/pm_gpu_ui.c || { echo "devstate FAIL: the ctrdev line is not drawn"; exit 1; }
echo "devstate OK"
