#ifndef PM_INTRO_BARS_H
#define PM_INTRO_BARS_H

/* WIDE2: black side bars for the intro (state_intro.c). The bars cover only the output columns that the intro 3D does not draw.
 * The intro map is a world map: its camera view is 12 20 296 200 (world.c:238). Widescreen (pm_wide 1) widens that view to the whole
 * 320 x 240 picture (cam_main.c:483), so the 3D covers all 400 columns and no bar is drawn. Fullscreen (pm_stretch 1, pm_wide 0) keeps
 * the view and scales the 3D x by 1.25 (pm_gpu.c rebuild_3d): the 3D covers columns 12 * 5 / 4 .. 308 * 5 / 4 - 1 = 15 .. 384.
 * The bars are the columns outside that, in UI x (column = 40 + x): left x -40 .. lx1, right x rx0 .. 359. Drawn after the world
 * (render_game_mode_frontUI). Only the intro mode gets them.
 * Pure: the host test (3ds/tests/wide2/bars_test.c) includes this header. */
#define PM_BAR_L0 (-40)
#define PM_BAR_R1 359
#define PM_BAR_Y0 0
#define PM_BAR_Y1 239
#define PM_INTRO_VP_X0 12
#define PM_INTRO_VP_X1 308

extern int pm_wide;    /* pm_gpu.c */
extern int pm_stretch; /* pm_gpu.c */
extern int pm_wout;    /* FSUI1, pm_gpu.c */

static inline int pm_intro_bars_on(int wout, int intro_mode) { return (wout && intro_mode) ? 1 : 0; }

/* the bar edges: left bar x PM_BAR_L0 .. *lx1 (empty when *lx1 < PM_BAR_L0), right bar *rx0 .. PM_BAR_R1 (empty when *rx0 > PM_BAR_R1) */
static inline void pm_intro_bar_edges(int wide, int stretch, int* lx1, int* rx0) {
    if (!stretch || wide) { *lx1 = PM_BAR_L0 - 1; *rx0 = PM_BAR_R1 + 1; return; } /* wide: the 3D covers all; native: no margin */
    *lx1 = PM_INTRO_VP_X0 * 5 / 4 - 40 - 1; /* column 15 minus 1, in UI x: -26 */
    *rx0 = PM_INTRO_VP_X1 * 5 / 4 - 40;     /* column 385, in UI x: 345 */
}

#endif
