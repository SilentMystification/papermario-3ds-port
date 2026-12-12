#pragma once
/* MODEWAIT: the walker wait at set_game_mode (pm_map.c __wrap_set_game_mode). The wait protects a walk in flight from the scene data
 * that the init of the new mode frees or overwrites. A mode needs no wait when its init frees no scene data and the aspect flags that
 * the walker reads (pm_wide, pm_stretch) stay: CHANGE_MAP and WORLD (MTX8), and END_FILE_SELECT (state_init_exit_file_select sets
 * flags, the map transition effect and the song only). Every writer of walker-read memory after the mode change still waits itself:
 * decode (pm_map.c), ROM read (pm_os.c rom_read), fxgfx copy, load_map_by_IDs. The ids equal GameModeIDs (game_modes.h, checked in pm_map.c). */
#define PM_MW_WORLD 4
#define PM_MW_CHANGE_MAP 5
#define PM_MW_END_FILE_SELECT 15
/* w, s: the flags of the new mode. pw, ps: the flags now. Returns 1 when the walker wait is needed. */
static inline int pm_mode_wait_needed(int mode, int w, int s, int pw, int ps) {
    const int frees_none = mode == PM_MW_CHANGE_MAP || mode == PM_MW_WORLD || mode == PM_MW_END_FILE_SELECT;
    return !(frees_none && w == pw && s == ps);
}
