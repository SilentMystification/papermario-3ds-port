/* MOVETEST: pm_fs1_allowed (pm_fpsmode.h): no draw skip in any demo state. */
#include <stdio.h>
#include "pm_fpsmode.h"
int main(void) {
    int s;
    if (!pm_fs1_allowed(0)) { printf("movetest FAIL fskip: no skip outside the demo\n"); return 1; }
    for (s = 1; s < 8; s++) {
        if (pm_fs1_allowed(s)) { printf("movetest FAIL fskip: skip in demo state %d\n", s); return 1; }
    }
    return 0;
}
