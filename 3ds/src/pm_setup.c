/* pm_setup.c: the shape folder of the console (ASSETS S5, user rule 2026-12-20).
 * pm_setup_shapes runs the shape converter (nd_shape_conv.c, the same code as the PC build.sh step) on the user's ROM and writes
 * sdmc:/3ds/PaperMario/data/shape. pm_shape_boot_pick decides the one base path: the data folder when its manifest is current,
 * else the packed copy (full build) or a setup request (lite build). The data folder is shared by both builds. */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include "nd_shape_conv.h"
#include "pm_assetfmt.h"
#include "pm_shape_pick.h"
#include "pm_setup.h"

#define PM_DATA_DIR "sdmc:/3ds/PaperMario/data"
#define PM_MANIFEST_PATH PM_DATA_DIR "/manifest.txt"

const char* pm_shape_dir = PM_SHAPE_ROMFS_DIR;

/* mkdir that accepts an existing folder; returns 0 when the folder exists after the call */
static int pm_setup_mkdir(const char* path) {
    if (mkdir(path, 0777) == 0) return 0;
    if (errno == EEXIST) return 0;
    return -1;
}

int pm_setup_shapes(const char* rom_path, void (*progress)(void* ctx, unsigned done, unsigned total), void* ctx) {
    NdShapeConvStats st;
    if (pm_setup_mkdir(PM_DATA_DIR) != 0) { fprintf(stderr, "pm_setup: cannot make %s\n", PM_DATA_DIR); return 1; }
    if (pm_setup_mkdir(PM_SHAPE_DATA_DIR) != 0) { fprintf(stderr, "pm_setup: cannot make %s\n", PM_SHAPE_DATA_DIR); return 1; }
    memset(&st, 0, sizeof st);
    st.progress = progress;
    st.ctx = ctx;
    return nd_shape_conv_run(rom_path, PM_SHAPE_DATA_DIR, &st);
}

int pm_shape_boot_pick(int lite, uint32_t rom_fnv) {
    static char text[8192];
    FILE* f;
    size_t n = 0;
    struct stat sb;
    const char* manifest = NULL;
    int data_present = stat(PM_SHAPE_DATA_DIR, &sb) == 0 && S_ISDIR(sb.st_mode);
    f = fopen(PM_MANIFEST_PATH, "rb");
    if (f) {
        n = fread(text, 1, sizeof text - 1, f);
        fclose(f);
        text[n] = 0;
        manifest = text;
    }
    int r = pm_shape_pick(lite, manifest, rom_fnv, data_present);
    pm_shape_dir = r == PM_SHAPE_DATA ? PM_SHAPE_DATA_DIR : PM_SHAPE_ROMFS_DIR;
    return r;
}
