/* pm_setup_force.h (SETUP6): the force switch file of the first-time setup. One path, one definition.
 * A file at PM_FORCE_PATH makes pm_shape_boot_run run the setup on the next boot. Two ways set it: the
 * forcesetup file made by hand (debug), and the Select menu row "Run first-time setup on next boot" (pm_options.c).
 * pm_shape_boot_run removes the file after a setup that finished, so the setup does not repeat each boot.
 * Only stdio: the host test (3ds/tools/setupforce_test.c) runs these helpers on a temp path. */
#ifndef PM_SETUP_FORCE_H
#define PM_SETUP_FORCE_H

#include <stdio.h>
#include <errno.h>

#define PM_FORCE_PATH "sdmc:/3ds/PaperMario/forcesetup"

/* Creates the empty file at path. 0 on success, 1 when the file cannot be made. */
static inline int pm_setup_force_set(const char* path) {
    FILE* f = fopen(path, "wb");
    if (!f) return 1;
    return fclose(f) == 0 ? 0 : 1;
}

/* 1 when the file at path exists. */
static inline int pm_setup_force_has(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

/* Removes the file at path. 0 when it is gone (removed, or it was not there), 1 when the remove failed. */
static inline int pm_setup_force_clear(const char* path) {
    if (remove(path) == 0) return 0;
    return errno == ENOENT ? 0 : 1;
}

#endif
