/* apthome_test.c: host test of the APT core 1 limit decision (3ds/include/pm_cpulim.h). Prints "apthome ok N/N" when every check passes. */
#include <stdio.h>
#include "pm_cpulim.h"

static int fails, checks;
#define CHECK(c, msg) do { checks++; if (!(c)) { fails++; printf("FAIL %s (line %d)\n", msg, __LINE__); } } while (0)

static PmCpuSt mk(int n3ds, int game) { PmCpuSt s = {0, 0, n3ds, game}; return s; }

static void test_single(void) {
    PmCpuSt s = mk(0, 80);
    CHECK(pm_cpu_event(&s, PM_CPU_SUSPEND) == 30, "suspend wants 30");
    CHECK(pm_cpu_event(&s, PM_CPU_RESTORE) == 80, "restore wants game 80");
    CHECK(pm_cpu_event(&s, PM_CPU_EXIT) == 30, "exit wants 30");
}

static void test_spam(void) {
    PmCpuSt s = mk(0, 80);
    int i, last = -1;
    /* SUSPEND, RESTORE, SUSPEND again before the restore: each event wants its own value at once */
    for (i = 0; i < 50; i++) {
        CHECK(pm_cpu_event(&s, PM_CPU_SUSPEND) == 30, "spam suspend wants 30");
        CHECK(pm_cpu_event(&s, PM_CPU_SUSPEND) == 30, "double suspend wants 30");
        CHECK(pm_cpu_event(&s, PM_CPU_RESTORE) == 80, "spam restore wants 80");
    }
    /* the last event is a suspend: never 80 while the HOME menu is open */
    last = pm_cpu_event(&s, PM_CPU_SUSPEND);
    CHECK(last == 30, "last suspend leaves 30");
    /* an extra restore without a suspend: game value */
    CHECK(pm_cpu_event(&s, PM_CPU_RESTORE) == 80, "restore without suspend wants 80");
    CHECK(pm_cpu_event(&s, PM_CPU_RESTORE) == 80, "second restore wants 80");
}

static void test_sleep_home(void) {
    PmCpuSt s = mk(0, 80);
    /* HOME open, then sleep, then wake while HOME still open: wake must not give the game value */
    CHECK(pm_cpu_event(&s, PM_CPU_SUSPEND) == 30, "home open");
    CHECK(pm_cpu_event(&s, PM_CPU_SLEEP) == 30, "sleep during HOME wants 30");
    CHECK(pm_cpu_event(&s, PM_CPU_WAKE) == 30, "wake during HOME wants 30 (not 80)");
    CHECK(pm_cpu_event(&s, PM_CPU_RESTORE) == 80, "restore after wake wants 80");
    /* ONWAKEUP then ONRESTORE in game: wake with no HOME gives the game value */
    CHECK(pm_cpu_event(&s, PM_CPU_SLEEP) == 30, "sleep in game wants 30 (O3DS)");
    CHECK(pm_cpu_event(&s, PM_CPU_WAKE) == 80, "wake in game wants 80");
    /* sleep, then HOME pressed on wake, then restore */
    CHECK(pm_cpu_event(&s, PM_CPU_SLEEP) == 30, "sleep again");
    CHECK(pm_cpu_event(&s, PM_CPU_SUSPEND) == 30, "home press while asleep wants 30");
    CHECK(pm_cpu_event(&s, PM_CPU_WAKE) == 30, "wake under HOME wants 30");
    CHECK(pm_cpu_event(&s, PM_CPU_RESTORE) == 80, "restore after HOME wants 80");
}

static void test_n3ds(void) {
    PmCpuSt s = mk(1, 80);
    /* N3DS: sleep and wake keep the value (the caller skips them); the wanted value is the game value unless HOME is open */
    CHECK(pm_cpu_event(&s, PM_CPU_SLEEP) == 80, "n3ds sleep wants game");
    CHECK(pm_cpu_event(&s, PM_CPU_WAKE) == 80, "n3ds wake wants game");
    CHECK(pm_cpu_event(&s, PM_CPU_SUSPEND) == 30, "n3ds home wants 30");
    CHECK(pm_cpu_event(&s, PM_CPU_SLEEP) == 30, "n3ds sleep under HOME wants 30");
    CHECK(pm_cpu_event(&s, PM_CPU_WAKE) == 30, "n3ds wake under HOME wants 30");
    CHECK(pm_cpu_event(&s, PM_CPU_RESTORE) == 80, "n3ds restore wants 80");
}

static void test_fallback(void) {
    /* the 80 to 79 rule: the game value 79 is used everywhere */
    PmCpuSt s = mk(0, 79);
    CHECK(pm_cpu_event(&s, PM_CPU_SUSPEND) == 30, "79: suspend 30");
    CHECK(pm_cpu_event(&s, PM_CPU_RESTORE) == 79, "79: restore wants 79");
}

/* random spam: after every event the wanted value is the one the invariant gives from the event history */
static void test_random(void) {
    unsigned seed = 12345u;
    int n3;
    for (n3 = 0; n3 < 2; n3++) {
        PmCpuSt s = mk(n3, 80);
        int home = 0, asleep = 0, k, want;
        for (k = 0; k < 20000; k++) {
            int ev;
            seed = seed * 1103515245u + 12345u;
            ev = (int)((seed >> 16) % 4u); /* SUSPEND, RESTORE, SLEEP, WAKE (exit tested above) */
            if (ev == 0) home = 1;
            else if (ev == 1) home = 0;
            else if (ev == 2) asleep = 1;
            else asleep = 0;
            want = pm_cpu_event(&s, ev);
            if (home) CHECK(want == 30, "random: HOME open wants 30");
            else if (!n3 && asleep) CHECK(want == 30, "random: asleep O3DS wants 30");
            else CHECK(want == 80, "random: game wants 80");
        }
        /* the last event always wins: a final RESTORE with no HOME leaves the game value */
        want = pm_cpu_event(&s, PM_CPU_WAKE);
        want = pm_cpu_event(&s, PM_CPU_RESTORE);
        CHECK(want == 80, "random: final restore wants 80");
    }
}

int main(void) {
    test_single();
    test_spam();
    test_sleep_home();
    test_n3ds();
    test_fallback();
    test_random();
    if (fails) { printf("apthome FAIL %d of %d\n", fails, checks); return 1; }
    printf("apthome ok %d/%d\n", checks, checks);
    return 0;
}
