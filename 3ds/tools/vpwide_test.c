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
    /* Wide, main camera: the demo rect 29 20 -262 177 maps (negative width) */
    fails += pm_vp_wide_full(1, 1, 29, 20, -262, 177) != 1;
    fails += pm_vp_wide_full(0, 1, 29, 20, -262, 177) != 0;
    /* Wide, main camera, other rects: no map */
    fails += pm_vp_wide_full(1, 1, 0, 0, 320, 240) != 0;
    fails += pm_vp_wide_full(1, 1, 12, 28, 296, 200) != 0;
    /* WIDEMARGIN: an opaque edge gives its own colour, both halves; a transparent edge (bit 0 clear) gives the grey */
    fails += pm_margin_fill(0x1F81u, 0xE1C1u) != 0x1F811F81u;
    fails += pm_margin_fill(0x0000u, 0xE1C1u) != 0xE1C1E1C1u;
    fails += pm_margin_fill(0x8000u, 0xE1C1u) != 0xE1C1E1C1u;
    fails += pm_margin_fill(0x0001u, 0xE1C1u) != 0x00010001u;
    return fails;
}
