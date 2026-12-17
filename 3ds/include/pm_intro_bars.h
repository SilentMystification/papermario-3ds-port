#ifndef PM_INTRO_BARS_H
#define PM_INTRO_BARS_H

/* WIDE2: black side bars for the intro (state_intro.c). The intro scene is 4:3 only: in Widescreen (pm_wide 1) the 320 px game
 * picture sits at columns 40..359 and the two wide margins are game x -40..-1 and 320..359. The bars fill both margins over the
 * full height, drawn after the world (render_game_mode_frontUI), so no background or stale pixel shows beside the 4:3 window.
 * Native (pm_wide 0) and Fullscreen (pm_stretch 1, pm_wide 0) have no margin: the bars stay off.
 * Pure: the host test (3ds/tests/wide2/bars_test.c) includes this header. */
#define PM_BAR_L0 (-40)
#define PM_BAR_L1 (-1)
#define PM_BAR_R0 320
#define PM_BAR_R1 359
#define PM_BAR_Y0 0
#define PM_BAR_Y1 239

extern int pm_wide; /* pm_gpu.c */
static inline int pm_intro_bars_on(int wide) { return wide ? 1 : 0; }

#endif
