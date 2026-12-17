/* WIDE2: host test of the intro side bars (pm_intro_bars.h). Prints `wide2 ok 6` when the bar extents and the on rule are right. */
#include <stdio.h>
#include "pm_intro_bars.h"

int main(void) {
    int fails = 0;
    int ok = 0;

#define CHECK(cond, name) do { if (cond) ok++; else { fails++; printf("wide2 FAIL %s\n", name); } } while (0)

    /* the left margin is the 40 columns before the 4:3 window (game x -40..-1) */
    CHECK(PM_BAR_L0 == -40 && PM_BAR_L1 == -1, "left bar extent");
    /* the right margin is the 40 columns after the 4:3 window (game x 320..359) */
    CHECK(PM_BAR_R0 == 320 && PM_BAR_R1 == 359, "right bar extent");
    /* the bars cover the full height of the 4:3 window */
    CHECK(PM_BAR_Y0 == 0 && PM_BAR_Y1 == 239, "bar height");
    /* the intro in the 400 px output (pm_wout 1, Widescreen or Fullscreen) gets the bars */
    CHECK(pm_intro_bars_on(1, 1) == 1, "bars on intro wout");
    /* Native (pm_wout 0) has no margin: no bars */
    CHECK(pm_intro_bars_on(0, 1) == 0, "no bars native");
    /* any other game mode (pm_wout 1) gets no bars */
    CHECK(pm_intro_bars_on(1, 0) == 0, "no bars other mode");

    if (fails == 0) printf("wide2 ok %d\n", ok);
    return fails;
}
