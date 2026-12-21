/* pm_setup.h: the shape folder of the console (ASSETS S5). See 3ds/src/pm_setup.c. */
#ifndef PM_SETUP_H
#define PM_SETUP_H

#include <stdint.h>

#define PM_SHAPE_DATA_DIR "sdmc:/3ds/PaperMario/data/shape"
#define PM_SHAPE_ROMFS_DIR "romfs:/shape"

/* The one base path of every shape read (nd_shape.c, pm_prefetch.c, pm_map.c). Set at boot by pm_shape_boot_pick. */
extern const char* pm_shape_dir;

/* Converts the ROM at rom_path into PM_SHAPE_DATA_DIR (<name>.nds, .seam, .dlc). progress (may be NULL) is called after each map.
 * Returns 0, or 1 on a fault (the message is on stderr). */
int pm_setup_shapes(const char* rom_path, void (*progress)(void* ctx, unsigned done, unsigned total), void* ctx);

/* Reads the data manifest and sets pm_shape_dir. Returns PM_SHAPE_DATA, PM_SHAPE_ROMFS or PM_SHAPE_SETUP (pm_shape_pick.h). */
int pm_shape_boot_pick(int lite, uint32_t rom_fnv);

/* ASSETS S8: the boot step (decision, setup, manifest last, shape base). rom_path: the ROM the game reads at boot. */
int pm_shape_boot_run(const char* rom_path, int lite);

#endif
