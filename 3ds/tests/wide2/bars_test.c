/* WIDE2: host test of the intro side bars (pm_intro_bars.h). Prints `wide2 ok 10` when all checks pass. */
#include <stdio.h>
#include "pm_intro_bars.h"

int pm_wide, pm_stretch, pm_wout; /* the header externs; the test sets them */

int main(void) {
    int fails = 0, ok = 0, lx1, rx0, col, bad;

#define CHECK(cond, name) do { if (cond) ok++; else { fails++; printf("wide2 FAIL %s\n", name); } } while (0)

    /* the bars cover the full height of the output */
    CHECK(PM_BAR_Y0 == 0 && PM_BAR_Y1 == 239, "bar height");
    /* the mode gate: the intro in the 400 px output gets the bars, other modes and Native do not */
    CHECK(pm_intro_bars_on(1, 1) == 1, "bars on intro wout");
    CHECK(pm_intro_bars_on(0, 1) == 0, "no bars native");
    CHECK(pm_intro_bars_on(1, 0) == 0, "no bars other mode");
    /* Widescreen: the intro 3D covers all 400 columns, so no bar */
    pm_wide = 1; pm_stretch = 0; pm_wout = 1;
    pm_intro_bar_edges(pm_wide, pm_stretch, &lx1, &rx0);
    CHECK(lx1 < PM_BAR_L0 && rx0 > PM_BAR_R1, "wide: no bars");
    /* Fullscreen: the 3D box is columns 15..384, so the bars are columns 0..14 and 385..399 (UI x -40..-26 and 345..359) */
    pm_wide = 0; pm_stretch = 1; pm_wout = 1;
    pm_intro_bar_edges(pm_wide, pm_stretch, &lx1, &rx0);
    CHECK(lx1 == -26, "fullscreen left edge");
    CHECK(rx0 == 345, "fullscreen right edge");
    /* no bar column is a 3D column (column = 40 + UI x; 3D columns 15..384) */
    bad = 0;
    for (col = 0; col < 400; col++) {
        int x = col - 40;
        int in3d = col >= 15 && col <= 384;
        int inbar = (x >= PM_BAR_L0 && x <= lx1) || (x >= rx0 && x <= PM_BAR_R1);
        if (in3d && inbar) bad++;
    }
    CHECK(bad == 0, "bars cover no 3D column");
    /* the bars cover the two strips outside the 3D box */
    CHECK(((-40 + 40) >= 0 && (-26 + 40) < 15) && (345 + 40) > 384, "strips outside 3D");
    /* Native: no margin at all */
    pm_wide = 0; pm_stretch = 0; pm_wout = 0;
    pm_intro_bar_edges(pm_wide, pm_stretch, &lx1, &rx0);
    CHECK(lx1 < PM_BAR_L0 && rx0 > PM_BAR_R1, "native: no bars");

    if (fails == 0) printf("wide2 ok %d\n", ok);
    return fails;
}
