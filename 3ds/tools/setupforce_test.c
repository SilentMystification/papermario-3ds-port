/* setupforce_test.c (SETUP6): the force switch file of the first-time setup (pm_setup_force.h): the set, the has and the clear helpers
 * on a temp path. The Select menu row and pm_shape_boot_run call these helpers. Prints "setupforce ok <n>" when every case holds, else
 * "setupforce FAIL <case>" and exit 1. The cases: set makes the file, a second set holds, clear removes it, a clear of a missing file is
 * 0, a set into a missing folder fails, and the 3DS path string is the one the boot reads. */
#include <stdio.h>
#include <string.h>
#include "pm_setup_force.h"

static int n_ok = 0;
static int check(const char* name, int got, int want) {
    if (got != want) { printf("setupforce FAIL %s: got %d want %d\n", name, got, want); return 0; }
    n_ok++;
    return 1;
}

int main(void) {
    static const char path[] = "setupforce_t.flag"; /* the working folder of the host test: removed at the end */
    static const char bad[] = "setupforce_no_such_dir/flag";
    int ok = 1;
    remove(path);
    ok &= check("has before set", pm_setup_force_has(path), 0);
    ok &= check("set", pm_setup_force_set(path), 0);
    ok &= check("has after set", pm_setup_force_has(path), 1);
    ok &= check("set again", pm_setup_force_set(path), 0);
    ok &= check("has after second set", pm_setup_force_has(path), 1);
    ok &= check("clear", pm_setup_force_clear(path), 0);
    ok &= check("has after clear", pm_setup_force_has(path), 0);
    ok &= check("clear missing", pm_setup_force_clear(path), 0);
    ok &= check("set into missing folder", pm_setup_force_set(bad), 1);
    ok &= check("has missing folder", pm_setup_force_has(bad), 0);
    ok &= check("boot path string", strcmp(PM_FORCE_PATH, "sdmc:/3ds/PaperMario/forcesetup") == 0, 1);
    remove(path);
    if (!ok) return 1;
    printf("setupforce ok %d\n", n_ok);
    return 0;
}
