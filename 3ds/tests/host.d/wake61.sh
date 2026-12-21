#!/bin/sh
# HOSTTIER: fast
# WAKE61: host test of pm_fps30_sched (pm_fpsmode.h, the 30 FPS schedule after a stall and after a wake). pm_main.c must call it.
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -I 3ds/include -o /tmp/wake61_t 3ds/tools/wake61_test.c || exit 1
/tmp/wake61_t || exit 1
grep -q 'pm_fps30_sched(sched_next, t, step_period, pm_wd_wake_frames)' 3ds/src/pm_main.c || { echo "wake61 FAIL: pm_main.c does not call pm_fps30_sched with the wake flag"; exit 1; }
