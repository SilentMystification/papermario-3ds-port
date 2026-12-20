/* pm_shape_pick.h: which shape folder the game reads at boot (ASSETS S5, user rule 2026-12-20). Pure: no file, no heap.
 * One base path in the code: data first, then the packed copy. The data folder is sdmc:/3ds/PaperMario/data/shape (pm_setup.c writes it).
 *   data  : the data folder exists and its manifest says the shape item is current (pm_assetfmt_redo is 0 for PM_ASSET_SHAPE).
 *   romfs : full build (packed copy) and the data folder is not current.
 *   setup : lite build (no packed copy) and the data folder is not current: the first-time setup (S8) must run first.
 * The data folder is never trusted without a current manifest. */
#ifndef PM_SHAPE_PICK_H
#define PM_SHAPE_PICK_H

#include <stdint.h>
#include "pm_assetfmt.h"

enum { PM_SHAPE_SETUP = -1, PM_SHAPE_ROMFS = 0, PM_SHAPE_DATA = 1 };

/* manifest: the text of data/manifest.txt, or NULL when the file is missing. data_present: the shape folder exists.
 * lite: 1 for the lite build (PM_NOASSET=1), 0 for the full build. rom_fnv: the ROM header FNV of this boot. */
static inline int pm_shape_pick(int lite, const char* manifest, uint32_t rom_fnv, int data_present) {
    PmAssetManifest m;
    if (data_present && manifest && pm_assetfmt_parse(manifest, &m) && !pm_assetfmt_redo(&m, rom_fnv, PM_ASSET_SHAPE))
        return PM_SHAPE_DATA;
    return lite ? PM_SHAPE_SETUP : PM_SHAPE_ROMFS;
}

/* The boot decision (ASSETS S8, shape item only in S5): 1 when the first-time setup must run before the game starts.
 * It runs when the force switch is set, when the data folder is missing, or when the manifest is missing, has no
 * rom line, has a different ROM header FNV, or has a shape item line that is missing or old (pm_assetfmt_redo). */
static inline int pm_shape_need_setup(const char* manifest, uint32_t rom_fnv, int data_present, int force) {
    PmAssetManifest m;
    if (force || !data_present) return 1;
    if (!manifest || !pm_assetfmt_parse(manifest, &m)) return 1;
    return pm_assetfmt_redo(&m, rom_fnv, PM_ASSET_SHAPE) ? 1 : 0;
}

#endif
