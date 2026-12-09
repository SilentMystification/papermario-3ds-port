/* APTHOME: the APT core 1 limit as a pure function of the event sequence (no APT call here, so the host test runs it).
 * Events: PM_CPU_SUSPEND (HOME menu opens), PM_CPU_RESTORE (game back in front), PM_CPU_SLEEP, PM_CPU_WAKE, PM_CPU_EXIT.
 * pm_cpu_event applies the event to the state and returns the wanted value: 30 while the HOME menu is open, 30 while asleep on
 * the O3DS, else the game value. Exit always wants 30. The caller applies the value at once; the last event always wins. */
#ifndef PM_CPULIM_H
#define PM_CPULIM_H

enum { PM_CPU_SUSPEND, PM_CPU_RESTORE, PM_CPU_SLEEP, PM_CPU_WAKE, PM_CPU_EXIT };

typedef struct { int home; int asleep; int n3ds; int game; } PmCpuSt;

static inline int pm_cpu_event(PmCpuSt* s, int ev) {
    switch (ev) {
    case PM_CPU_SUSPEND: s->home = 1; break;
    case PM_CPU_RESTORE: s->home = 0; break;
    case PM_CPU_SLEEP: s->asleep = 1; break;
    case PM_CPU_WAKE: s->asleep = 0; break;
    case PM_CPU_EXIT: return 30;
    default: break;
    }
    if (s->home) return 30;
    if (!s->n3ds && s->asleep) return 30;
    return s->game;
}

#endif
