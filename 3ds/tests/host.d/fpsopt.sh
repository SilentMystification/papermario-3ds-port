#!/bin/sh
# HOSTTIER: fast
# FPSOPT: pm_fps_opt.h (R2d) region defaults, the 25/30 and 50/60 choices, and the step gap (pm_pace.h) per choice. US (30/60) gives gap 2 on every step.
T=$(mktemp -d) || exit 1
cat > $T/t.c <<'CEOF'
#include <stdio.h>
#include "pm_fps_opt.h"
#include "pm_pace.h"
int main(void) {
    int ok = 1;
    if (!pm_fps_region_pal("PAL") || pm_fps_region_pal("US") || pm_fps_region_pal("JP") || pm_fps_region_pal("CN") || pm_fps_region_pal("PALX") || pm_fps_region_pal("PA") || pm_fps_region_pal(NULL)) { printf("fpsopt FAIL: region\n"); ok = 0; }
    if (pm_game_fps_default(1) != 25 || pm_game_fps_default(0) != 30 || pm_disp_fps_default(1) != 50 || pm_disp_fps_default(0) != 60) { printf("fpsopt FAIL: defaults\n"); ok = 0; }
    for (int v = -1; v <= 61; v++) {
        int g = v == 25 || v == 30, d = v == 50 || v == 60;
        if (pm_game_fps_ok(v) != g || pm_disp_fps_ok(v) != d) { printf("fpsopt FAIL: choice %d\n", v); ok = 0; }
    }
    /* step gap per game rate on the 60 Hz panel counter: 30 gives 2 every step, 25 gives 2 and 3 with mean 2.4 */
    PmPace p; pm_pace_init(&p, 60, 30);
    for (int i = 0; i < 1000; i++) if (pm_pace_gap(&p) != 2) { printf("fpsopt FAIL: 30 gap at step %d\n", i); ok = 0; break; }
    pm_pace_init(&p, 60, 25);
    unsigned sum = 0; int bad = 0;
    for (int i = 0; i < 100; i++) { unsigned g = pm_pace_gap(&p); sum += g; if (g != 2 && g != 3) bad = 1; }
    if (bad || sum != 240) { printf("fpsopt FAIL: 25 gaps sum %u bad %d\n", sum, bad); ok = 0; }
    printf(ok ? "fpsopt ok\n" : "fpsopt FAIL\n");
    return ok ? 0 : 1;
}
CEOF
sh 3ds/tools/hostlink.sh -Wall -Wextra -Werror -I 3ds/include -o $T/t $T/t.c || { echo "fpsopt FAIL: compile"; exit 1; }
$T/t || { echo "fpsopt FAIL"; exit 1; }
rm -rf "$T"
