#ifndef PM_FRONT_ASPECT_H
#define PM_FRONT_ASPECT_H

/* FSFRONT: the aspect flags of a game mode, pure (the host test 3ds/tests/front/front_test.c includes this header).
 * Fullscreen (wide 0, stretch 1) for every Resolution Mode while the mode is a front mode or a demo is active:
 *   front modes: startup (everything before the save is loaded), logos, title screen, language select (+ END), file select (+ END),
 *   intro, ENTER_DEMO_WORLD, DEMO.
 *   demo_active: demoState != DEMO_STATE_NONE, any mode.
 * Other modes keep the user setting: wide = wide_cfg, stretch = stretch_cfg && !wide (Native 0 0, Fullscreen 0 1, Widescreen 1 0).
 * The ids equal GameModeIDs (src/game_modes.h): game_modes.c checks them with _Static_assert. */
#define PM_FA_STARTUP 0
#define PM_FA_LOGOS 1
#define PM_FA_TITLE_SCREEN 2
#define PM_FA_ENTER_DEMO_WORLD 3
#define PM_FA_LANGUAGE_SELECT 12
#define PM_FA_END_LANGUAGE_SELECT 13
#define PM_FA_FILE_SELECT 14
#define PM_FA_END_FILE_SELECT 15
#define PM_FA_INTRO 16
#define PM_FA_DEMO 17

static inline int pm_front_mode(int mode) {
    return mode == PM_FA_STARTUP || mode == PM_FA_LOGOS || mode == PM_FA_TITLE_SCREEN || mode == PM_FA_ENTER_DEMO_WORLD ||
        mode == PM_FA_LANGUAGE_SELECT || mode == PM_FA_END_LANGUAGE_SELECT ||
        mode == PM_FA_FILE_SELECT || mode == PM_FA_END_FILE_SELECT ||
        mode == PM_FA_INTRO || mode == PM_FA_DEMO;
}

/* wide, stretch: the flags of the mode (out). */
static inline void pm_front_aspect(int mode, int demo_active, int wide_cfg, int stretch_cfg, int* wide, int* stretch) {
    if (demo_active || pm_front_mode(mode)) {
        *wide = 0;
        *stretch = 1;
        return;
    }
    *wide = wide_cfg ? 1 : 0;
    *stretch = (stretch_cfg && !*wide) ? 1 : 0;
}

#endif
