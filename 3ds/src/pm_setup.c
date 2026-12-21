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
#include "pm_port.h"

#define PM_DATA_DIR "sdmc:/3ds/PaperMario/data"
#define PM_MANIFEST_PATH PM_DATA_DIR "/manifest.txt"
#define PM_MANIFEST_TMP PM_DATA_DIR "/manifest.tmp"
#define PM_FORCE_PATH "sdmc:/3ds/PaperMario/forcesetup" /* debug switch: a file here forces the setup */

const char* pm_shape_dir = PM_SHAPE_ROMFS_DIR;
static char pm_setup_id[8] = "?";  /* the ROM id (game code and region, header bytes 0x3B-0x3E) for the screen (screen) */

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

/* FNV-1a 32 bit (the hash of pm_os.c) of the first 0x40 bytes of the ROM file; 0 when the file cannot be read. */
static uint32_t pm_setup_rom_fnv(const char* rom_path) {
    unsigned char h[0x40];
    FILE* f = fopen(rom_path, "rb");
    size_t n;
    if (!f) return 0;
    n = fread(h, 1, sizeof h, f);
    fclose(f);
    if (n != sizeof h) return 0;
    uint32_t x = 2166136261u;
    for (size_t i = 0; i < sizeof h; i++) x = (x ^ h[i]) * 16777619u;
    return x;
}

/* ROM id: 4 header bytes 0x3B-0x3E (game code and region), printable ones only; "?" when the ROM cannot be read. */
static void pm_setup_read_id(const char* rom_path) {
    unsigned char h[0x40];
    FILE* f = fopen(rom_path, "rb");
    size_t n = 0, i;
    if (f) { n = fread(h, 1, sizeof h, f); fclose(f); }
    if (n != sizeof h) { strcpy(pm_setup_id, "?"); return; }
    for (i = 0; i < 4; i++) pm_setup_id[i] = (h[0x3B + i] >= 0x20 && h[0x3B + i] < 0x7f) ? (char)h[0x3B + i] : '?';
    pm_setup_id[4] = 0;
}

/* The manifest is written LAST (after every item): a tmp file, then rename. */
static int pm_setup_write_manifest(uint32_t fnv) {
    FILE* f = fopen(PM_MANIFEST_TMP, "wb");
    if (!f) return 1;
    fprintf(f, "rom %08x\nitem %d %d\n", (unsigned)fnv, PM_ASSET_SHAPE, pm_assetfmt_cur(PM_ASSET_SHAPE));
    if (fclose(f) != 0) return 1;
    remove(PM_MANIFEST_PATH);
    return rename(PM_MANIFEST_TMP, PM_MANIFEST_PATH) == 0 ? 0 : 1;
}


static void pm_setup_progress(void* ctx, unsigned done, unsigned total) {
    char text[160];
    (void)ctx;
    pm_log_w("setup: shape %u of %u", done, total);
    snprintf(text, sizeof text, "First-time setup: map %u of %u\n\nROM id %s\n\nThe game starts when the setup is done.\n", done, total, pm_setup_id);
    pm_gpu_bottom_text(text);
}

/* ASSETS S8 boot step (before the game): the redo decision, the setup when it asks, the manifest written last, then the shape base.
 * lite: 1 for the lite build. Returns the pm_shape_pick result (PM_SHAPE_DATA, PM_SHAPE_ROMFS or PM_SHAPE_SETUP). */
int pm_shape_boot_run(const char* rom_path, int lite) {
    static char text[8192];
    FILE* f;
    size_t n = 0;
    struct stat sb;
    const char* manifest = NULL;
    uint32_t fnv = pm_setup_rom_fnv(rom_path);
    pm_setup_read_id(rom_path);
    int data_present = stat(PM_SHAPE_DATA_DIR, &sb) == 0 && S_ISDIR(sb.st_mode);
    int force = stat(PM_FORCE_PATH, &sb) == 0;
    f = fopen(PM_MANIFEST_PATH, "rb");
    if (f) {
        n = fread(text, 1, sizeof text - 1, f);
        fclose(f);
        text[n] = 0;
        manifest = text;
    }
    if (pm_shape_need_setup(manifest, fnv, data_present, force)) {
        pm_log_w("setup: shape redo (rom %08x, data %d, force %d)", (unsigned)fnv, data_present, force);
        if (fnv != 0 && pm_setup_shapes(rom_path, pm_setup_progress, NULL) == 0 && pm_setup_write_manifest(fnv) == 0)
            pm_log_w("setup done: shape");
        else
            pm_log_w("setup failed: shape (the shape base falls back to the packed copy, or the lite build has no shapes)");
    } else {
        pm_log_w("setup: nothing to do");
    }
    return pm_shape_boot_pick(lite, fnv);
}
