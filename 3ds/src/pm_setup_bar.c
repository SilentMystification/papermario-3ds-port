/* pm_setup_bar.c: the progress math and the text bar of the first-time setup (ASSETS S8, SETUP2). Pure C: the host test
 * (3ds/tests/host.d/shapebar) builds it. The bar weight is the decompressed byte count of each map, so a big map moves the bar more. */
#include <stdio.h>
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
