/* shapepick_test.c (ASSETS11): the boot choice of the shape folder (pm_shape_pick.h) and the setup decision (pm_shape_need_setup).
 * Prints "shapepick ok <n>" when every case holds, else "shapepick FAIL <case>" and exit 1. The cases are the lite and the full build
 * with: a current data folder, a missing folder, a stale item format, another ROM header FNV. */
#include <stdio.h>
#include <string.h>
#include "pm_shape_pick.h"

static int n_ok = 0;
static int check(const char* name, int got, int want) {
    if (got != want) { printf("shapepick FAIL %s: got %d want %d\n", name, got, want); return 0; }
    n_ok++;
    return 1;
}

int main(void) {
    char cur[128], stale[128], other[128];
    const uint32_t fnv = 0x1234u, fnv2 = 0x9999u;
    int ok = 1;
    snprintf(cur, sizeof cur, "rom %08x\nitem %d %d\n", (unsigned)fnv, PM_ASSET_SHAPE, pm_assetfmt_cur(PM_ASSET_SHAPE));
    snprintf(stale, sizeof stale, "rom %08x\nitem %d %d\n", (unsigned)fnv, PM_ASSET_SHAPE, pm_assetfmt_cur(PM_ASSET_SHAPE) + 1);
    snprintf(other, sizeof other, "rom %08x\nitem %d %d\n", (unsigned)fnv2, PM_ASSET_SHAPE, pm_assetfmt_cur(PM_ASSET_SHAPE));
    ok &= check("lite data current", pm_shape_pick(1, cur, fnv, 1), PM_SHAPE_DATA);
    ok &= check("full data current", pm_shape_pick(0, cur, fnv, 1), PM_SHAPE_DATA);
    ok &= check("lite no data folder", pm_shape_pick(1, cur, fnv, 0), PM_SHAPE_SETUP);
    ok &= check("full no data folder", pm_shape_pick(0, cur, fnv, 0), PM_SHAPE_ROMFS);
    ok &= check("lite no manifest", pm_shape_pick(1, NULL, fnv, 1), PM_SHAPE_SETUP);
    ok &= check("full no manifest", pm_shape_pick(0, NULL, fnv, 1), PM_SHAPE_ROMFS);
    ok &= check("lite stale item", pm_shape_pick(1, stale, fnv, 1), PM_SHAPE_SETUP);
    ok &= check("full stale item", pm_shape_pick(0, stale, fnv, 1), PM_SHAPE_ROMFS);
    ok &= check("lite other rom", pm_shape_pick(1, other, fnv, 1), PM_SHAPE_SETUP);
    ok &= check("full other rom", pm_shape_pick(0, other, fnv, 1), PM_SHAPE_ROMFS);
    ok &= check("need setup current", pm_shape_need_setup(cur, fnv, 1, 0), 0);
    ok &= check("need setup no folder", pm_shape_need_setup(cur, fnv, 0, 0), 1);
    ok &= check("need setup no manifest", pm_shape_need_setup(NULL, fnv, 1, 0), 1);
    ok &= check("need setup other rom", pm_shape_need_setup(other, fnv, 1, 0), 1);
    ok &= check("need setup stale item", pm_shape_need_setup(stale, fnv, 1, 0), 1);
    ok &= check("need setup force", pm_shape_need_setup(cur, fnv, 1, 1), 1);
    if (!ok) return 1;
    printf("shapepick ok %d\n", n_ok);
    return 0;
}
