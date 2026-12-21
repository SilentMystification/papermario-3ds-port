#!/bin/sh
# HOSTTIER: fast
# FPSROWS: the Game speed and Display speed option rows (R2d). Ids from pm_fps_opt.h are below RW_MAP (100), not one of the ids the
# pm_options.c enum sets (0..14 and the 100+ ranges), and distinct. The cycle functions flip 25|30 and 50|60 and refuse the other values.
T=$(mktemp -d) || exit 1
cat > $T/t.c <<'CEOF'
#include <stdio.h>
#include "pm_fps_opt.h"
int main(void) {
    int ok = 1;
    if (PM_RW_GFPS < 15 || PM_RW_DFPS >= 100 || PM_RW_GFPS == PM_RW_DFPS) { printf("fpsrows FAIL: ids %d %d\n", PM_RW_GFPS, PM_RW_DFPS); ok = 0; }
    if (pm_game_fps_next(25) != 30 || pm_game_fps_next(30) != 25) { printf("fpsrows FAIL: game cycle\n"); ok = 0; }
    if (pm_disp_fps_next(50) != 60 || pm_disp_fps_next(60) != 50) { printf("fpsrows FAIL: disp cycle\n"); ok = 0; }
    if (!pm_game_fps_ok(pm_game_fps_next(30)) || !pm_disp_fps_ok(pm_disp_fps_next(50))) { printf("fpsrows FAIL: cycle leaves the choices\n"); ok = 0; }
    printf(ok ? "fpsrows ok\n" : "fpsrows FAIL\n");
    return ok ? 0 : 1;
}
CEOF
sh 3ds/tools/hostlink.sh -Wall -Wextra -Werror -I 3ds/include -o $T/t $T/t.c || { echo "fpsrows FAIL: compile"; exit 1; }
$T/t || { echo "fpsrows FAIL"; exit 1; }
# the enum in pm_options.c takes the header values
grep -q "RW_GFPS = PM_RW_GFPS, RW_DFPS = PM_RW_DFPS" 3ds/src/pm_options.c || { echo "fpsrows FAIL: enum"; exit 1; }
rm -rf "$T"
