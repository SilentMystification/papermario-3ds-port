#ifndef PM_VPWIDE_H
#define PM_VPWIDE_H

/* WIDEVP: 1 when set_cam_viewport gives the full wide picture (0 0 320 240) for this rect.
 * wide: pm_wide. main_cam: the camera is CAM_DEFAULT or CAM_BATTLE.
 * Rects: 12 20 296 200 (PT53, the standard game view) and 12 28 296 184 (title and logos, state_title_screen.c:193, state_logos.c:84).
 * Pure: the host test (3ds/tools/vpwide_test.c) includes this header. Native (wide 0) is never changed. */
static inline int pm_vp_wide_full(int wide, int main_cam, int x, int y, int w, int h) {
    if (!wide || !main_cam) return 0;
    if (x == 12 && y == 20 && w == 296 && h == 200) return 1;
    if (x == 12 && y == 28 && w == 296 && h == 184) return 1;
    return 0;
}

#endif
