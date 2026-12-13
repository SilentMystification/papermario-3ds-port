#include <stdio.h>
#include "pm_fpsmode.h"
/* WAKE61 host test: the 30 FPS schedule after a stall (pm_fps30_sched). Tick values are small integers; period 100. */
int main(void) {
    const unsigned long long p = 100ull;
    /* on time: the schedule is kept */
    if (pm_fps30_sched(1000ull, 1050ull, p, 0u) != 1000ull) { printf("wake61 FAIL on time\n"); return 1; }
    /* a load stall (no wake): at most 3 steps owed */
    if (pm_fps30_sched(1000ull, 2000ull, p, 0u) != 2000ull - 3ull * p) { printf("wake61 FAIL load owed\n"); return 1; }
    /* after a wake: no step owed, the schedule restarts at now (no burst of 3 unpaced steps) */
    if (pm_fps30_sched(1000ull, 2000ull, p, 1u) != 2000ull) { printf("wake61 FAIL wake restart\n"); return 1; }
    /* after a wake the schedule is restarted only past 3 steps: a small lag is kept */
    if (pm_fps30_sched(1000ull, 1250ull, p, 1u) != 1000ull) { printf("wake61 FAIL wake small lag\n"); return 1; }
    printf("wake61 PASS\n");
    return 0;
}
