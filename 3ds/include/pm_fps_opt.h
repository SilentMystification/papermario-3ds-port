#ifndef PM_FPS_OPT_H
#define PM_FPS_OPT_H
/* R2d: PAL speed options (options.ini keys game_fps and disp_fps). game_fps is the game logic step rate (25 or 30 steps a
 * second). disp_fps is the display frame rate (50 or 60). The default is the speed of the region: PAL 25 and 50, the others
 * 30 and 60. A value outside the two choices is refused by the loader (pm_options.c). Integers only. */
#define PM_GAME_FPS_PAL 25
#define PM_GAME_FPS_NTSC 30
#define PM_DISP_FPS_PAL 50
#define PM_DISP_FPS_NTSC 60

/* 1 when the region key (PM_REGION_STR: US, PAL, JP, CN) is PAL. */
static inline int pm_fps_region_pal(const char* r) { return r && r[0] == 'P' && r[1] == 'A' && r[2] == 'L' && r[3] == 0; }
static inline int pm_game_fps_ok(int v) { return v == PM_GAME_FPS_PAL || v == PM_GAME_FPS_NTSC; }
static inline int pm_disp_fps_ok(int v) { return v == PM_DISP_FPS_PAL || v == PM_DISP_FPS_NTSC; }
static inline int pm_game_fps_default(int pal) { return pal ? PM_GAME_FPS_PAL : PM_GAME_FPS_NTSC; }
static inline int pm_disp_fps_default(int pal) { return pal ? PM_DISP_FPS_PAL : PM_DISP_FPS_NTSC; }

#endif
