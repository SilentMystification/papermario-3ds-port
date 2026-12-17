#ifndef PM_INTRO_BARS_H
#define PM_INTRO_BARS_H

/* WIDE2E: the intro is a 4:3 scene. Widescreen (the wide setting) shows the Native picture in the intro: pm_wide 0, so no WIDEVP
 * widening of the intro view 12 20 296 200 (cam_main.c:482-483, world.c:238) and the 3D sits at columns 52..348 at 1:1 (pm_gpu.c
 * rebuild_3d). Fullscreen (stretch 1) keeps its rule: the 3D is 1.25 x, columns 15..384.
 * Bars: the output columns outside the 4:3 window (game x 0..319 at columns 40..359) and outside the 3D picture, UI x:
 *   Widescreen (wide setting): left -40..-1, right 320..359 (columns 0..39 and 360..399)
 *   Fullscreen: left -40..-26, right 345..359 (columns 0..14 and 385..399)
 * drawn after the world (render_game_mode_frontUI). Only the intro mode gets them. Native (setting 0, stretch 0) never does.
 * Pure: the host test (3ds/tests/wide2/bars_test.c) includes this header. */
#define PM_BAR_L0 (-40)
#define PM_BAR_R1 359
#define PM_BAR_Y0 0
#define PM_BAR_Y1 239
#define PM_INTRO_VP_X0 12
#define PM_INTRO_VP_X1 308

extern int pm_wide_cfg; /* pm_gpu.c: the wide setting */
extern int pm_wide;     /* pm_gpu.c */
extern int pm_stretch;  /* pm_gpu.c */
extern int pm_wout;     /* FSUI1, pm_gpu.c */

/* the intro aspect flags for the wide setting: Native picture (wide 0, stretch 0) for Widescreen, the old Fullscreen rule (wide 0, stretch 1) otherwise */
static inline void pm_intro_aspect(int wide_cfg, int* wide, int* stretch) {
    *wide = 0;
    *stretch = wide_cfg ? 0 : 1;
}

static inline int pm_intro_bars_on(int wout, int wide_cfg, int intro_mode) { return (intro_mode && (wout || wide_cfg)) ? 1 : 0; }

/* the bar edges: left bar PM_BAR_L0 .. *lx1 (empty when *lx1 < PM_BAR_L0), right bar *rx0 .. PM_BAR_R1 (empty when *rx0 > PM_BAR_R1) */
static inline void pm_intro_bar_edges(int wide_cfg, int stretch, int* lx1, int* rx0) {
    if (stretch) { /* Fullscreen: the 3D box is columns 12*5/4 .. 308*5/4 - 1 = 15 .. 384 */
        *lx1 = PM_INTRO_VP_X0 * 5 / 4 - 40 - 1; /* -26 */
        *rx0 = PM_INTRO_VP_X1 * 5 / 4 - 40;     /* 345 */
        return;
    }
    if (wide_cfg) { /* Widescreen: the 4:3 window is columns 40..359 */
        *lx1 = -1;
        *rx0 = 320;
        return;
    }
    *lx1 = PM_BAR_L0 - 1; /* Native: no bar */
    *rx0 = PM_BAR_R1 + 1;
}

#endif
