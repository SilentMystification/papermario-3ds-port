/* nd_shape_conv.h: the shape converter as a library (ASSETS S5). The same code runs on the host (tools/nd_shape_conv_main.c, build.sh)
 * and on the console (pm_setup.c writes sdmc:/3ds/PaperMario/data/shape). Source: 3ds/src/nd_shape_conv.c. */
#ifndef ND_SHAPE_CONV_H
#define ND_SHAPE_CONV_H

typedef struct NdShapeConvStats {
    void* ctx;                                                   /* passed to progress */
    void (*progress)(void* ctx, unsigned done, unsigned total); /* after each map; may be NULL */
    const char* bin_dir;                                         /* NULL: read the ROM. Else the folder of <name>.bin (host test: assets/us/mapfs/geom) */
    unsigned maps, bytes, reloc, nop, dlc_secs, dlc_bytes;       /* results */
    unsigned dlc_lists, dlc_refused, dlc_missing, dlc_fullbad, dlc_maxb, dlc_maxl;
} NdShapeConvStats;

/* rom_path: the ROM file (stdio: sdmc:/... on the console). It is read at the asset offsets only. out_dir: receives <name>.nds, .seam, .dlc.
 * Returns 0. Returns 1 on a fault (the message goes to stderr; nothing exits). */
int nd_shape_conv_run(const char* rom_path, const char* out_dir, NdShapeConvStats* st);

#endif
