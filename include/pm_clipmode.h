/* pm_clipmode.h: the GPU user clip switch (CULL7), Select menu Debug tab row "GPU user clip", RAM only (pm_options.c, pm_gpu.c).
 * The fragment-stage user clip (GPUREG_FRAGOP_CLIP, pm_gpu.c sh_user_clip) takes four data words, a plane d0 x + d1 y + d2 z + d3 w >= 0 in clip space.
 * The projection of the game (pm_gpu.c:257): clip z / w runs -1 at the near plane, so the near plane is z + w = 0 and a point with w <= 0 is behind the eye.
 * The plane is homogeneous (no constant term), so it cuts through the origin of clip space only; a plane that cuts w at a positive value cannot be given.
 *   0 normal:  (0, 0, 0, 1), the plane w >= 0 (the state before the switch existed).
 *   1 off:     clip enable 0 for the native raw draws (no user clip).
 *   2 z 0.95:  (0, 0, 1, 0.95), the plane z + 0.95 w >= 0, i.e. z / w >= -0.95: 5 percent inside the near plane, so a vertex with z / w in [-1, -0.95) is
 *              cut by the hardware before it reaches the near plane (a w <= 0 vertex is on the far side of this plane whenever z < 0).
 *   3 z 0.8:   (0, 0, 1, 0.8), the same rule at z / w >= -0.8. */
#ifndef PM_CLIPMODE_H
#define PM_CLIPMODE_H

enum { PM_CLIP_NORMAL = 0, PM_CLIP_OFF = 1, PM_CLIP_Z95 = 2, PM_CLIP_Z80 = 3, PM_CLIP_NSTATES = 4 };

/* 1 when the user clip is enabled in this state */
static inline int pm_clip_enable(int mode) { return mode != PM_CLIP_OFF; }

/* the four data words of the state (the words are sent as f32tof24 by pm_gpu.c) */
static inline void pm_clip_data(int mode, float d[4]) {
    d[0] = 0.f;
    d[1] = 0.f;
    d[2] = (mode == PM_CLIP_Z95 || mode == PM_CLIP_Z80) ? 1.f : 0.f;
    d[3] = mode == PM_CLIP_Z95 ? 0.95f : mode == PM_CLIP_Z80 ? 0.8f : 1.f;
}

/* the label of the state in the menu */
static inline const char* pm_clip_name(int mode) {
    switch (mode) {
    case PM_CLIP_OFF: return "Off";
    case PM_CLIP_Z95: return "z 0.95";
    case PM_CLIP_Z80: return "z 0.8";
    default: return "Normal";
    }
}

#endif
