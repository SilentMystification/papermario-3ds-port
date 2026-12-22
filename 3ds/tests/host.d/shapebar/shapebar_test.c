/* shapebar_test.c: the setup progress math (pm_setup_bar.c). Prints "shapebar ok" or the first failing check and exits 1. */
#include <stdio.h>
#include <string.h>
#include "pm_setup_bar.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("shapebar FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main(void) {
    char b[32];
    char t[16];
    /* weights: a map of 2 MB and two of 1 MB: the bar follows the bytes, not the map count */
    CHECK(pm_bar_permille(0, 4000000ull) == 0);
    CHECK(pm_bar_permille(1000000ull, 4000000ull) == 250);
    CHECK(pm_bar_permille(2000000ull, 4000000ull) == 500);
    CHECK(pm_bar_permille(4000000ull, 4000000ull) == 1000);
    CHECK(pm_bar_permille(5ull, 0ull) == 0);
    CHECK(pm_bar_permille(1ull, 3ull) == 333);
    /* ETA: 10 s elapsed at a quarter done: 30 s left */
    CHECK(pm_bar_eta_s(10000u, 1000000ull, 4000000ull) == 30u);
    CHECK(pm_bar_eta_s(10000u, 0ull, 4000000ull) == 0u);
    CHECK(pm_bar_eta_s(10000u, 4000000ull, 4000000ull) == 0u);
    /* an 18 MB total: the 64 bit math keeps the permille exact */
    CHECK(pm_bar_permille(9018000ull, 18036000ull) == 500);
    CHECK(pm_bar_permille(18035999ull, 18036000ull) == 999);
    /* the bar text: 8 cells, 250 permille gives 2 filled */
    pm_bar_text(b, sizeof b, 8, 250);
    CHECK(strcmp(b, "[##------]") == 0);
    pm_bar_text(b, sizeof b, 8, 0);
    CHECK(strcmp(b, "[--------]") == 0);
    pm_bar_text(b, sizeof b, 8, 1000);
    CHECK(strcmp(b, "[########]") == 0);
    pm_bar_text(b, sizeof b, 8, 999);
    CHECK(strcmp(b, "[#######-]") == 0);
    pm_bar_text(b, 5, 8, 500);
    CHECK(b[0] == 0);
    /* the time text */
    pm_fmt_hms(t, sizeof t, 75u);
    CHECK(strcmp(t, "1:15") == 0);
    pm_fmt_hms(t, sizeof t, 3725u);
    CHECK(strcmp(t, "1:02:05") == 0);
    pm_fmt_hms(t, sizeof t, 0u);
    CHECK(strcmp(t, "0:00") == 0);
    /* the worker rule: cores (N3DS 0, 2, and 1 with the core 1 limit; O3DS 0, and 1 with it), capped by (free - 12 MB) / 2 MB per worker.
     * Inputs are the malloc heap free bytes (pm_heap_free_kb), not the application region (near 0 on the console). */
    CHECK(pm_setup_pick_workers(1, 0, 64ull << 20) == 2u);
    CHECK(pm_setup_pick_workers(1, 0, 12ull << 20) == 1u);
    CHECK(pm_setup_pick_workers(0, 1, 64ull << 20) == 2u);
    CHECK(pm_setup_pick_workers(0, 1, 48ull << 20) == 2u);  /* 3dsx 48 MB: 2 cores, 18 MB spare */
    CHECK(pm_setup_pick_workers(0, 1, 31ull << 20) == 2u);  /* 19 MB spare: 9 by memory, 2 cores */
    CHECK(pm_setup_pick_workers(0, 1, 16ull << 20) == 2u);  /* 4 MB spare: 2 by memory */
    CHECK(pm_setup_pick_workers(0, 1, 15ull << 20) == 1u);  /* 3 MB spare: 1 by memory */
    CHECK(pm_setup_pick_workers(0, 0, 64ull << 20) == 1u);
    CHECK(pm_setup_pick_workers(1, 1, 20ull << 20) == 3u);  /* 8 MB spare: 4 by memory, 3 cores */
    /* the real console inputs: N3DS heap free about 36 MB after the ROM gives 3 workers; O3DS heap free 3 MB gives 1 */
    CHECK(pm_setup_pick_workers(1, 1, 36ull << 20) == 3u);
    CHECK(pm_setup_pick_workers(1, 0, 36ull << 20) == 2u);
    CHECK(pm_setup_pick_workers(0, 1, 3ull << 20) == 1u);
    /* SETUP4: the top screen redraw: first draw, identical text (skip), changed text (draw) */
    CHECK(pm_setup_redraw_due(NULL, "Load 10%") == 1);
    CHECK(pm_setup_redraw_due("Load 10%", "Load 10%") == 0);
    CHECK(pm_setup_redraw_due("Load 10%", "Load 11%") == 1);
    CHECK(pm_setup_redraw_due("", "x") == 1);
    if (fails) return 1;
    printf("shapebar ok\n");
    return 0;
}
