#ifndef PM_INTRO_BARS_H
#define PM_INTRO_BARS_H

/* FSFRONT: the intro is Fullscreen for every Resolution Mode (pm_front_aspect.h: wide 0, stretch 1). The 3D is 1.25 x in X,
 * columns 15..384 (the intro view 12 20 296 200 at 12*5/4 .. 308*5/4 - 1). Bars: the output columns outside that box, UI x:
 *   left -40..-26, right 345..359 (columns 0..14 and 385..399)
 * drawn after the world (state_intro.c intro_side_bars). Only the intro mode gets them.
 * Pure: the host test (3ds/tests/wide2/bars_test.c) includes this header. */
#define PM_BAR_L0 (-40)
#define PM_BAR_R1 359
#define PM_BAR_Y0 0
#define PM_BAR_Y1 239
#define PM_INTRO_VP_X0 12
#define PM_INTRO_VP_X1 308

/* the intro bars: on in the intro mode only (the intro is always Fullscreen, so the output is 400 px) */
static inline int pm_intro_bars_on(int intro_mode) { return intro_mode ? 1 : 0; }

/* the bar edges: left bar PM_BAR_L0 .. *lx1, right bar *rx0 .. PM_BAR_R1 (the Fullscreen 3D box) */
static inline void pm_intro_bar_edges(int* lx1, int* rx0) {
    *lx1 = PM_INTRO_VP_X0 * 5 / 4 - 40 - 1; /* -26 */
    *rx0 = PM_INTRO_VP_X1 * 5 / 4 - 40;     /* 345 */
}

#endif
