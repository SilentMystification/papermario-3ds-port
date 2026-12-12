#include <stdio.h>
#include "pm_modewait.h"
/* MODEWAIT host test: pm_mode_wait_needed. Each case: mode, new w, new s, old w, old s, needed. */
static const int cs[][6] = {
    { 5, 0, 0, 0, 0, 0 }, { 4, 1, 0, 1, 0, 0 }, { 15, 0, 0, 0, 0, 0 }, { 15, 0, 1, 0, 1, 0 },
    { 5, 1, 0, 0, 0, 1 }, { 4, 0, 1, 0, 0, 1 }, { 15, 0, 0, 1, 0, 1 }, { 15, 0, 0, 0, 1, 1 },
    { 14, 0, 0, 0, 0, 1 }, { 2, 1, 0, 1, 0, 1 }, { 8, 0, 0, 0, 0, 1 }, { 9, 0, 0, 0, 0, 1 },
    { 7, 0, 0, 0, 0, 1 }, { 16, 0, 1, 0, 1, 1 }, { 17, 0, 0, 0, 0, 1 }, { 13, 0, 0, 0, 0, 1 },
};
int main(void) {
    for (unsigned i = 0; i < sizeof cs / sizeof cs[0]; i++) {
        if (pm_mode_wait_needed(cs[i][0], cs[i][1], cs[i][2], cs[i][3], cs[i][4]) != cs[i][5]) { printf("modewait FAIL %u\n", i); return 1; }
    }
    printf("modewait ok\n");
    return 0;
}
