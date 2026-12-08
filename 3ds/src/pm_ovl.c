/* BEHAVFIX (port layer, no game logic): static data of a code overlay gets its initial value at each load (pm_ovl.h). */
#include <stdlib.h>
#include <string.h>
#include "pm_ovl.h"

extern void pm_log_e(const char* fmt, ...);

static unsigned char* ovl_save; /* the initial value of all rows, taken before the game runs any overlay */

void pm_ovl_load(const void* romStart, const void* romEnd) {
    const unsigned tag = (unsigned)(unsigned long)romStart;
    int i;

    if (ovl_save == NULL) { /* the first load of the boot, before any overlay code */
        size_t n = pm_ovl_data1 - pm_ovl_data0;
        ovl_save = malloc(n + 1);
        if (ovl_save == NULL) {
            pm_log_e("ovl: out of memory %u", (unsigned)n);
            return;
        }
        memcpy(ovl_save, pm_ovl_data0, n);
    }
    /* a linked overlay has an empty range with its own tag in the top byte 0x71 */
    if (romStart != romEnd || (tag >> 24) != 0x71) {
        return;
    }
    for (i = 0; i < pm_ovl_rst_n; i++) {
        const PmOvlRst* r = &pm_ovl_rst[i];
        if (r->tag != tag) {
            continue;
        }
        if (r->d1 > r->d0) {
            memcpy(r->d0, ovl_save + (r->d0 - pm_ovl_data0), r->d1 - r->d0);
        }
        if (r->b1 > r->b0) {
            memset(r->b0, 0, r->b1 - r->b0);
        }
        return;
    }
}
