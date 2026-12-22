/* pm_setup_bar.c: the progress math and the text bar of the first-time setup (ASSETS S8, SETUP2). Pure C: the host test
 * (3ds/tests/host.d/shapebar) builds it. The bar weight is the decompressed byte count of each map, so a big map moves the bar more. */
#include <stdio.h>
#include <string.h>
#include "pm_setup_bar.h"

unsigned pm_bar_permille(unsigned long long done_w, unsigned long long total_w) {
    unsigned long long p;
    if (total_w == 0) return 0;
    if (done_w >= total_w) return 1000;
    p = done_w * 1000ull / total_w;
    return (unsigned)p;
}

unsigned pm_bar_eta_s(unsigned elapsed_ms, unsigned long long done_w, unsigned long long total_w) {
    unsigned long long rem, ms;
    if (done_w == 0 || total_w <= done_w) return 0;
    rem = total_w - done_w;
    ms = (unsigned long long)elapsed_ms * rem / done_w;
    return (unsigned)(ms / 1000ull);
}

void pm_bar_text(char* out, unsigned n, unsigned cells, unsigned permille) {
    unsigned fill, i;
    if (permille > 1000u) permille = 1000u;
    fill = permille * cells / 1000u;
    if (n < cells + 3u) { if (n) out[0] = 0; return; }
    out[0] = '[';
    for (i = 0; i < cells; i++) out[1 + i] = i < fill ? '#' : '-';
    out[1 + cells] = ']';
    out[2 + cells] = 0;
}

void pm_fmt_hms(char* out, unsigned n, unsigned secs) {
    unsigned h = secs / 3600u, m = (secs / 60u) % 60u, s = secs % 60u;
    if (n < 12) { if (n) out[0] = 0; return; }
    if (h) snprintf(out, n, "%u:%02u:%02u", h, m, s);
    else snprintf(out, n, "%u:%02u", m, s);
}

#define PM_SETUP_RESERVE (12ull << 20)  /* bytes kept free for the game after the setup */
#define PM_SETUP_WORKER (2ull << 20)    /* the need of one converter worker: the measured 0.5 MB (SETUP2) with 4x margin */

/* free_bytes: the malloc heap free bytes (pm_heap_free_kb), the memory the game can allocate. Not the application region: the heap
 * takes the region left after boot, so region minus used is near 0 on the console.
 * Cores: N3DS 0, 2 always, and 1 with the core 1 limit call (cpu_ok); O3DS 0 and 1 with cpu_ok. Workers: the cores, capped by the memory. */
unsigned pm_setup_pick_workers(int n3ds, int cpu_ok, unsigned long long free_bytes) {
    unsigned long long spare, by_mem;
    unsigned cores = n3ds ? (cpu_ok ? 3u : 2u) : (cpu_ok ? 2u : 1u);
    if (free_bytes < PM_SETUP_RESERVE) return 1;
    spare = free_bytes - PM_SETUP_RESERVE;
    by_mem = spare / PM_SETUP_WORKER;
    if (by_mem < cores) return by_mem < 1 ? 1u : (unsigned)by_mem;
    return cores;
}

/* SETUP4: the top screen is drawn again only when its text changed (NULL last: never drawn yet). */
int pm_setup_redraw_due(const char* last, const char* text) {
    if (!last) return 1;
    return strcmp(last, text) != 0;
}
