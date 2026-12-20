/* FSFRONT host test: pm_front_aspect (3ds/include/pm_front_aspect.h). Table: each mode id 0..17 x demo_active 0/1 x the three
 * Resolution Modes (Native 0 0, Fullscreen 0 1, Widescreen 1 0) -> expected (wide, stretch). Prints `front ok N` when all pass. */
#include <stdio.h>
#include "pm_front_aspect.h"

/* the expected rule, written out per row: front modes and demo give 0 1; other modes give the user setting */
static int is_front_id(int mode) {
    return mode == 0 || mode == 1 || mode == 2 || mode == 3 || mode == 12 || mode == 13 || mode == 14 || mode == 15 || mode == 16 || mode == 17;
}

int main(void) {
    static const int settings[3][2] = { { 0, 0 }, { 0, 1 }, { 1, 0 } }; /* Native, Fullscreen, Widescreen */
    int fails = 0, ok = 0;
    for (int mode = 0; mode <= 17; mode++) {
        for (int demo = 0; demo <= 1; demo++) {
            for (int si = 0; si < 3; si++) {
                int w, s, ew, es;
                int wcfg = settings[si][0], scfg = settings[si][1];
                pm_front_aspect(mode, demo, wcfg, scfg, &w, &s);
                if (demo || is_front_id(mode)) {
                    ew = 0; es = 1;
                } else {
                    ew = wcfg; es = (scfg && !wcfg) ? 1 : 0;
                }
                if (w == ew && s == es) ok++;
                else { fails++; printf("front FAIL mode %d demo %d setting %d got %d %d want %d %d\n", mode, demo, si, w, s, ew, es); }
            }
        }
    }
    /* chapter screen (kmr_22, CHAPW1, src/effects/chapter_change.c): a world mode, not in the front list, demoState NONE: the user
     * setting applies, so Widescreen gives wide 1 and Fullscreen gives stretch 1 with wide 0 */
    {
        int w, s;
        pm_front_aspect(4, 0, 1, 0, &w, &s);
        if (w == 1 && s == 0) ok++; else { fails++; printf("front FAIL chapter widescreen wide %d stretch %d\n", w, s); }
        pm_front_aspect(4, 0, 0, 1, &w, &s);
        if (w == 0 && s == 1) ok++; else { fails++; printf("front FAIL chapter fullscreen wide %d stretch %d\n", w, s); }
    }
    if (fails == 0) printf("front ok %d\n", ok);
    return fails;
}
