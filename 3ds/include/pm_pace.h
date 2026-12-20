#ifndef PM_PACE_H
#define PM_PACE_H
/* R2d: fractional game-step schedule. A step rate F (steps per second) on a counter of panel vblanks at H per second
 * (60 for the 3DS LCD counter C3D_FrameCounter) has H/F vblanks per step, not always an integer (60/25 = 2.4).
 * pm_pace_gap gives the vblanks from this step to the next one. The accumulator keeps no division: after n steps the
 * sum of the gaps is floor(n * H / F), so the schedule does not drift. With H = 60, F = 30 every gap is 2 (the old
 * PM_VBLANKS_PER_STEP). */
typedef struct { unsigned panel_hz, step_hz, acc; } PmPace;

static inline void pm_pace_init(PmPace* p, unsigned panel_hz, unsigned step_hz) {
    p->panel_hz = panel_hz;
    p->step_hz = step_hz ? step_hz : 1u;
    p->acc = 0;
}

/* Gap in vblanks from the current step to the next. Call once per step, in order. */
static inline unsigned pm_pace_gap(PmPace* p) {
    unsigned g = 0;
    p->acc += p->panel_hz;
    while (p->acc >= p->step_hz) { p->acc -= p->step_hz; g++; }
    return g;
}

#endif
