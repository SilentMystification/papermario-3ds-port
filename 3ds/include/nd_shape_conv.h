/* nd_shape_conv.h: the shape converter as a library (ASSETS S5). The same code runs on the host (tools/nd_shape_conv_main.c, build.sh)
 * and on the console (pm_setup.c writes sdmc:/3ds/PaperMario/data/shape). Source: 3ds/src/nd_shape_conv.c.
 * PARCONV: the maps run on a pool of workers. Each worker has its own state (NdScW), its own ROM handle and its own scratch; the
 * output of a run is the same bytes for any worker count (each file is written whole to <name>.tmp, then renamed). */
#ifndef ND_SHAPE_CONV_H
#define ND_SHAPE_CONV_H

/* The threads of a run, given by the caller (the console: pm_thread_create; the host test: pthreads). thr NULL: one worker, the calling thread. */
typedef struct NdShapeThr {
    void* (*spawn)(void (*fn)(void* arg), void* arg, unsigned idx); /* starts fn(arg) on a thread (idx: the worker number, for the core); NULL: did not start */
    void (*join)(void* handle);                                     /* waits for the thread */
    unsigned (*ms)(void);                                           /* a millisecond clock for the timing lines; NULL: no timing */
    void (*sleep_ms)(unsigned ms);                                  /* the calling thread waits (the progress poll); may be NULL */
    void (*tick)(void* ctx);                                        /* called by the calling thread about every 100 ms while the workers run (the progress screen); may be NULL */
} NdShapeThr;

typedef struct NdShapeConvStats {
    void* ctx;                                                   /* passed to the callbacks */
    void (*plan)(void* ctx, unsigned items, unsigned weight);    /* once, before the maps: the number of maps and the sum of their weights (decompressed bytes) */
    void (*progress)(void* ctx, unsigned done, unsigned total); /* after each map, from the worker that did it; may be NULL. Called from several threads: must be thread safe */
    void (*item)(void* ctx, const char* name, unsigned weight, unsigned conv_ms, unsigned write_ms); /* after each map, same rules; may be NULL */
    void (*start)(void* ctx, const char* name); /* before each map, same rules; may be NULL */
    void (*worker_end)(void* ctx, unsigned id, unsigned maps); /* when a worker ends (on its thread): the maps it converted; may be NULL */
    const char* parts_dir;                                       /* SDPACK1: NULL, or a folder that also gets <name>.nds, .seam, .dlc (the parts of the pack; host test) */
    const char* bin_dir;                                         /* NULL: read the ROM. Else the folder of <name>.bin (host test: assets/us/mapfs/geom) */
    unsigned workers;                                            /* 0 or 1: serial. Up to 4 with thr */
    const NdShapeThr* thr;
    unsigned maps, bytes, reloc, nop, dlc_secs, dlc_bytes;       /* results */
    unsigned dlc_lists, dlc_refused, dlc_missing, dlc_fullbad, dlc_maxb, dlc_maxl;
    unsigned total_weight, conv_ms, write_ms;                    /* results: the weight sum, and the summed convert and write times (ms, 0 without thr->ms) */
} NdShapeConvStats;

/* rom_path: the ROM file (stdio: sdmc:/... on the console). It is read at the asset offsets only. out_dir: receives <name>.nds, .seam, .dlc.
 * Returns 0. Returns 1 on a fault (the message goes to stderr; nothing exits). */
int nd_shape_conv_run(const char* rom_path, const char* out_dir, NdShapeConvStats* st);

#endif
