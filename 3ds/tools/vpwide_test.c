/* WIDEVP: pm_vp_wide_full (3ds/include/pm_vpwide.h). Native and non-main cameras never map; wide maps the two game rects only.
 * Exit 0: all checks pass. Each failed check adds 1 to the exit code. */
#include "pm_vpwide.h"

int main(void) {
    int fails = 0;
    /* Native: nothing maps */
    fails += pm_vp_wide_full(0, 1, 12, 20, 296, 200) != 0;
    fails += pm_vp_wide_full(0, 1, 12, 28, 296, 184) != 0;
    /* Wide, main camera: PT53 rect and the title/logos rect map */
    fails += pm_vp_wide_full(1, 1, 12, 20, 296, 200) != 1;
    fails += pm_vp_wide_full(1, 1, 12, 28, 296, 184) != 1;
    /* Wide, other camera: no map */
    fails += pm_vp_wide_full(1, 0, 12, 28, 296, 184) != 0;
    /* Wide, main camera, other rects: no map (demo rect 29 20 -262 177, file select stays 4:3) */
    fails += pm_vp_wide_full(1, 1, 29, 20, -262, 177) != 0;
    fails += pm_vp_wide_full(1, 1, 0, 0, 320, 240) != 0;
    fails += pm_vp_wide_full(1, 1, 12, 28, 296, 200) != 0;
    return fails;
}
