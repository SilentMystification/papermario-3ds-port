#!/bin/sh
# HOSTTIER: fast
# DISPCADENCE (R2d): display frames on the 60 Hz panel counter for disp_fps 50 and 60. Each 60 vblanks give 50 frames (50) and 60 frames (60),
# gaps 1 or 2 for 50 and 1 for 60, and the 50 schedule has no drift over 6000 vblanks. Interp shows two frames per step: 2 x game_fps = disp_fps (25/50, 30/60).
T=$(mktemp -d) || exit 1
cat > $T/t.c <<'CEOF'
#include <stdio.h>
#include "pm_fps_opt.h"
#include "pm_pace.h"
int main(void) {
    int ok = 1;
    for (unsigned step = 50; step <= 60; step += 10) {
        PmPace p; pm_pace_init(&p, 60, step);
        unsigned vb = 0, frames60 = 0, bad = 0, n = 0;
        while (vb < 6000) { unsigned g = pm_pace_gap(&p); if (g < 1 || g > 2) bad = 1; vb += g; n++; }
        /* frames shown in the first 60 vblanks: count the gaps that end inside 60 */
        PmPace q; pm_pace_init(&q, 60, step); unsigned t = 0; while (1) { unsigned g = pm_pace_gap(&q); if (t + g > 60) break; t += g; frames60++; }
        printf("disp %u: frames per 60 vblanks %u, frames in 6000 vblanks %u (want %u), gaps 1..2 %s\n", step, frames60, n, step * 100, bad ? "BAD" : "ok");
        if (frames60 != step || n != step * 100 || bad || vb != 6000) ok = 0;
    }
    if (2 * pm_game_fps_default(1) != pm_disp_fps_default(1) || 2 * pm_game_fps_default(0) != pm_disp_fps_default(0)) ok = 0;
    if (2 * PM_GAME_FPS_PAL != PM_DISP_FPS_PAL || 2 * PM_GAME_FPS_NTSC != PM_DISP_FPS_NTSC) ok = 0;
    printf(ok ? "dispcadence ok\n" : "dispcadence FAIL\n");
    return ok ? 0 : 1;
}
CEOF
sh 3ds/tools/hostlink.sh -Wall -Wextra -Werror -I 3ds/include -o $T/t $T/t.c || { echo "dispcadence FAIL: compile"; exit 1; }
$T/t || { echo "dispcadence FAIL"; exit 1; }
rm -rf "$T"
