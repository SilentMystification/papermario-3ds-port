/* WIDE2E, FSFRONT: host test of the intro side bars (pm_intro_bars.h) and the WIDEVP table (pm_vpwide.h).
 * Prints `wide2 ok 11` when all checks pass. */
#include <stdio.h>
#include "pm_intro_bars.h"
#include "pm_vpwide.h"

int pm_wide_cfg, pm_wide, pm_stretch, pm_wout; /* the header externs; the test sets them */

static int cols_3d_ok(int lo, int hi, int lx1, int rx0) { /* no column in lo..hi (3D) is covered by a bar */
    int col, bad = 0;
    for (col = 0; col < 400; col++) {
        int x = col - 40;
        int in3d = col >= lo && col <= hi;
        int inbar = (x >= PM_BAR_L0 && x <= lx1) || (x >= rx0 && x <= PM_BAR_R1);
        if (in3d && inbar) bad++;
    }
    return bad == 0;
}

int main(void) {
    int fails = 0, ok = 0, lx1, rx0;

#define CHECK(cond, name) do { if (cond) ok++; else { fails++; printf("wide2 FAIL %s\n", name); } } while (0)

    CHECK(PM_BAR_Y0 == 0 && PM_BAR_Y1 == 239, "bar height");
    /* the bar gate: the intro mode only (the intro is Fullscreen for every setting) */
    CHECK(pm_intro_bars_on(1) == 1, "bars on intro");
    CHECK(pm_intro_bars_on(0) == 0, "no bars other modes");
    /* Fullscreen: the 3D box is columns 15..384, the bars are columns 0..14 and 385..399 */
    pm_intro_bar_edges(&lx1, &rx0);
    CHECK(lx1 == -26, "fullscreen left edge");
    CHECK(rx0 == 345, "fullscreen right edge");
    CHECK(cols_3d_ok(15, 384, lx1, rx0), "fullscreen bars leave the 3D box");
    /* WIDEVP table: the intro (pm_wide 0 in Widescreen) keeps the 12 20 296 200 view; the other modes unchanged */
    CHECK(pm_vp_wide_full(0, 1, 12, 20, 296, 200) == 0, "intro view not widened in widescreen");
    CHECK(pm_vp_wide_full(1, 1, 12, 20, 296, 200) == 1, "world view widened when wide (other modes)");
    CHECK(pm_vp_wide_full(1, 1, 12, 28, 296, 184) == 1, "title view widened when wide (unchanged)");
    CHECK(pm_vp_wide_full(1, 1, 29, 20, -262, 177) == 1, "demo view widened when wide (unchanged)");
    CHECK(pm_vp_wide_full(1, 0, 12, 20, 296, 200) == 0, "non-main camera not widened (unchanged)");

    if (fails == 0) printf("wide2 ok %d\n", ok);
    return fails;
}
