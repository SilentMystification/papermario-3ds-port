/* pm_setup.c: the shape folder of the console (ASSETS S5, user rule 2026-12-20).
 * pm_setup_shapes runs the shape converter (nd_shape_conv.c, the same code as the PC build.sh step) on the user's ROM and writes
 * sdmc:/3ds/PaperMario/data/shape. pm_shape_boot_pick decides the one base path: the data folder when its manifest is current,
 * else the packed copy (full build) or a setup request (lite build). The data folder is shared by both builds. */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdlib.h>
#include "nd_shape_conv.h"
#include "pm_assetfmt.h"
#include "pm_shape_pick.h"
#include "pm_setup.h"
#include "pm_setup_force.h" /* SETUP6: PM_FORCE_PATH and the force file helpers */
#include "pm_port.h"
#include "pm_thread.h"
#include "pm_setup_bar.h"
#include "nd_shape_conv.h"
#include <3ds.h>

unsigned pm_ticks(void); unsigned pm_tick_hz(void); /* pm_main.c */

#define PM_DATA_DIR "sdmc:/3ds/PaperMario/data"
#define PM_MANIFEST_PATH PM_DATA_DIR "/manifest.txt"
#define PM_MANIFEST_TMP PM_DATA_DIR "/manifest.tmp"

const char* pm_shape_dir = PM_SHAPE_ROMFS_DIR;
static char pm_setup_id[8] = "?";  /* the ROM id (game code and region, header bytes 0x3B-0x3E) for the screen (screen) */

unsigned pm_uptime_ms(void);      /* pm_main.c: ms since the first call */
extern volatile int pm_cpu_state; /* pm_log.c: 0 when the core 1 limit call succeeded (core 1 threads are allowed) */
unsigned pm_heap_free_kb(void);   /* pm_mem.c: the malloc heap free KB (what the game can allocate) */

/* PARCONV: the setup progress. Workers add with atomics; the name of the last started map is copied under a spin flag (once per map).
 * Read by the calling thread (tick): the top screen. */
typedef struct PmSetupProg {
    u32 maps_done, maps_total;   /* atomic */
    u32 w_done, w_total;         /* atomic: the byte weights (decompressed bytes) */
    u32 conv_ms, write_ms;       /* atomic: summed over the workers */
    u32 t0;                      /* the setup start, ms */
    u32 workers;
    int n3ds;
    u32 lock;                    /* spin flag of cur */
    char cur[17];                /* the last started map name */
} PmSetupProg;
static PmSetupProg sp;
static char pm_setup_step[16] = "shapes";

/* The worker threads: the core of each worker (set at spawn, read in its log lines) and the entry data of each (kept until the join). */
#define PM_SETUP_MAXW 4u
static int pm_setup_core[PM_SETUP_MAXW];
typedef struct PmSetupWk { void (*fn)(void*); void* arg; unsigned idx; } PmSetupWk;
static PmSetupWk pm_setup_wk[PM_SETUP_MAXW];

static void pm_setup_lock(void) { while (__atomic_test_and_set(&sp.lock, __ATOMIC_ACQUIRE)) { } }
static void pm_setup_unlock(void) { __atomic_clear(&sp.lock, __ATOMIC_RELEASE); }

/* The top screen: the load bar (byte weighted), the step, the map name, maps done, workers, elapsed time and ETA. Once per 250 ms at most. */
static void pm_setup_draw(void) {
    char bar[64], el[16], eta[16], cur[17], text[400];
    u32 wd = __atomic_load_n(&sp.w_done, __ATOMIC_ACQUIRE), wt = __atomic_load_n(&sp.w_total, __ATOMIC_ACQUIRE);
    u32 md = __atomic_load_n(&sp.maps_done, __ATOMIC_ACQUIRE), mt = __atomic_load_n(&sp.maps_total, __ATOMIC_ACQUIRE);
    u32 now = pm_uptime_ms(), dt = now - sp.t0;
    pm_setup_lock();
    memcpy(cur, sp.cur, sizeof cur);
    pm_setup_unlock();
    pm_bar_text(bar, sizeof bar, 40, pm_bar_permille(wd, wt));
    pm_fmt_hms(el, sizeof el, dt / 1000u);
    pm_fmt_hms(eta, sizeof eta, pm_bar_eta_s(dt, wd, wt));
    snprintf(text, sizeof text, "First-time setup: %s\n\n%s %u%%\n\nmap %s\nmaps %u of %u   workers %u\nelapsed %s   eta %s\n",
             pm_setup_step, bar, pm_bar_permille(wd, wt) / 10u, cur, md, mt, sp.workers, el, eta);
    pm_gpu_top_text(text);
}

static u32 pm_setup_last_draw;
/* called by the converter's calling thread about every 100 ms: draws when 250 ms passed */
static void pm_setup_tick(void* ctx) {
    u32 now = pm_uptime_ms();
    (void)ctx;
    if (now - pm_setup_last_draw < 250u) return;
    pm_setup_last_draw = now;
    pm_setup_draw();
}

static void pm_setup_plan(void* ctx, unsigned items, unsigned weight) {
    (void)ctx;
    __atomic_store_n(&sp.maps_total, items, __ATOMIC_RELEASE);
    __atomic_store_n(&sp.w_total, weight, __ATOMIC_RELEASE);
    pm_log_w("setup: %u maps, %u bytes", items, weight);
}

/* The worker count that started (sp.workers counts the spawned threads, not the pick). */
static void pm_setup_wend(void* ctx, unsigned id, unsigned maps) {
    (void)ctx;
    pm_log_w("setup: worker %u done on core %d, maps %u", id, pm_setup_core[id], maps);
}

static void pm_setup_start(void* ctx, const char* name) {
    (void)ctx;
    pm_setup_lock();
    snprintf(sp.cur, sizeof sp.cur, "%s", name);
    pm_setup_unlock();
}

static void pm_setup_item(void* ctx, const char* name, unsigned weight, unsigned conv_ms, unsigned write_ms) {
    (void)ctx;
    __atomic_add_fetch(&sp.w_done, weight, __ATOMIC_ACQ_REL);
    __atomic_add_fetch(&sp.conv_ms, conv_ms, __ATOMIC_ACQ_REL);
    __atomic_add_fetch(&sp.write_ms, write_ms, __ATOMIC_ACQ_REL);
    pm_log_w("setup: map %s bytes %u convert %u ms write %u ms", name, weight, conv_ms, write_ms);
}

static void pm_setup_prog(void* ctx, unsigned done, unsigned total) {
    (void)ctx;
    (void)total;
    __atomic_store_n(&sp.maps_done, done, __ATOMIC_RELEASE);
}

/* The worker threads: pm_thread.c (the port's thread layer). Worker 0 on core 0; worker 1 on core 2 (N3DS) or core 1 (O3DS, after the core 1
 * limit); worker 2 (N3DS, after the core 1 limit) on core 1. The pick (pm_setup_pick_workers) never gives more workers than these cores.
 * Each worker logs its core when it starts; sp.workers counts the threads that were created. */
static void pm_setup_entry(void* p) {
    PmSetupWk* w = (PmSetupWk*)p;
    pm_log_w("setup: worker %u started on core %d", w->idx, pm_setup_core[w->idx]);
    w->fn(w->arg);
}

static void* pm_setup_spawn(void (*fn)(void*), void* arg, unsigned idx) {
    int core;
    Thread t;
    if (idx >= PM_SETUP_MAXW) return NULL;
    core = idx == 0 ? 0 : (idx == 1 && sp.n3ds ? 2 : 1);
    pm_setup_core[idx] = core;
    pm_setup_wk[idx].fn = fn;
    pm_setup_wk[idx].arg = arg;
    pm_setup_wk[idx].idx = idx;
    t = pm_thread_create(pm_setup_entry, &pm_setup_wk[idx], 96 * 1024, 0x30, core, "setup");
    if (t) __atomic_add_fetch(&sp.workers, 1u, __ATOMIC_ACQ_REL);
    return (void*)t;
}

static void pm_setup_join(void* h) {
    Thread t = (Thread)h;
    threadJoin(t, U64_MAX);
    threadFree(t);
}

static void pm_setup_sleep(unsigned ms) { svcSleepThread((s64)ms * 1000000); }

/* mkdir that accepts an existing folder; returns 0 when the folder exists after the call */
static int pm_setup_mkdir(const char* path) {
    if (mkdir(path, 0777) == 0) return 0;
    if (errno == EEXIST) return 0;
    return -1;
}

int pm_setup_shapes(const char* rom_path, unsigned workers) {
    NdShapeConvStats st;
    NdShapeThr thr;
    u32 t0;
    int rc;
    if (pm_setup_mkdir(PM_DATA_DIR) != 0) { fprintf(stderr, "pm_setup: cannot make %s\n", PM_DATA_DIR); return 1; }
    if (pm_setup_mkdir(PM_SHAPE_DATA_DIR) != 0) { fprintf(stderr, "pm_setup: cannot make %s\n", PM_SHAPE_DATA_DIR); return 1; }
    memset(&st, 0, sizeof st);
    memset(&thr, 0, sizeof thr);
    thr.spawn = pm_setup_spawn;
    thr.join = pm_setup_join;
    thr.ms = pm_uptime_ms;
    thr.sleep_ms = pm_setup_sleep;
    thr.tick = pm_setup_tick;
    st.plan = pm_setup_plan;
    st.start = pm_setup_start;
    st.item = pm_setup_item;
    st.progress = pm_setup_prog;
    st.worker_end = pm_setup_wend;
    st.workers = workers;
    st.thr = &thr;
    sp.workers = 0; /* counted by pm_setup_spawn */
    t0 = pm_uptime_ms();
    rc = nd_shape_conv_run(rom_path, PM_SHAPE_DATA_DIR, &st);
    pm_log_w("setup: total convert %u ms write %u ms, wall %u ms, workers picked %u started %u, result %d", st.conv_ms, st.write_ms,
             pm_uptime_ms() - t0, workers, sp.workers, rc);
    return rc;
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
        {
            char text[160];
            bool n3 = false;
            unsigned long long heap;
            unsigned w;
            APT_CheckNew3DS(&n3);
            heap = (unsigned long long)pm_heap_free_kb() << 10; /* the malloc heap free: the memory the converter can take */
            w = pm_setup_pick_workers(n3 ? 1 : 0, pm_cpu_state == 0, heap);
            sp.n3ds = n3 ? 1 : 0;
            sp.t0 = pm_uptime_ms();
            pm_log_w("setup: workers picked %u (N3DS %d, core 1 limit %s, heap free %u KB)", w, sp.n3ds,
                     pm_cpu_state == 0 ? "set" : "not set", (unsigned)(heap >> 10));
            snprintf(text, sizeof text, "First-time setup\n\nROM id %s\n\nThe game starts when the setup is done.\n", pm_setup_id);
            pm_gpu_bottom_text(text);
            pm_setup_draw();
            if (fnv != 0 && pm_setup_shapes(rom_path, w) == 0 && pm_setup_write_manifest(fnv) == 0) {
            pm_log_w("setup done: shape");
            if (pm_setup_force_clear(PM_FORCE_PATH)) pm_log_w("setup: force file not removed (the setup repeats next boot)"); /* SETUP6 */
        } else
            pm_log_w("setup failed: shape (the shape base falls back to the packed copy, or the lite build has no shapes)");
            pm_setup_draw();
        }
    } else {
        pm_log_w("setup: nothing to do");
    }
    return pm_shape_boot_pick(lite, fnv);
}

/* SDPROBE: one-time SD throughput probe (boot). An 8 MB scratch file is written once, then read at 4 KB, 64 KB, 256 KB and 1 MB per call
 * with the stdio buffer off. The rates go to the log at warn level. The marker file keeps the probe to one run per install. */
#define PM_PROBE_PATH PM_DATA_DIR "/sdprobe.bin"
#define PM_PROBE_MARK PM_DATA_DIR "/sdprobe.txt"
#define PM_PROBE_BYTES (8u * 1024u * 1024u)
void pm_sd_probe(void) {
    static const unsigned sz[4] = { 4096u, 65536u, 262144u, 1048576u };
    unsigned char* blk;
    struct stat mk;
    FILE* f;
    if (stat(PM_PROBE_MARK, &mk) == 0) return;
    if (pm_setup_mkdir(PM_DATA_DIR) != 0) return;
    blk = malloc(1048576u); /* 1 MB block, freed at the end of the probe (boot heap) */
    if (!blk) { pm_log_w("sd probe: no 1 MB block"); return; }
    f = fopen(PM_PROBE_PATH, "rb");
    if (!f) {
        f = fopen(PM_PROBE_PATH, "wb");
        if (!f) { pm_log_w("sd probe: cannot write %s", PM_PROBE_PATH); return; }
        memset(blk, 0x5a, 1048576u);
        for (unsigned k = 0; k < PM_PROBE_BYTES; k += 1048576u) fwrite(blk, 1, 1048576u, f);
        fclose(f);
        f = fopen(PM_PROBE_PATH, "rb");
        if (!f) { free(blk); return; }
    }
    fseek(f, 0, SEEK_END); /* the size of an older file is not checked: a short file is read as far as it goes */
    double rate256 = 0.0; /* STREAM1: the 256 KB call rate, kept in sdprobe.txt for the ROM piece size (pm_romload.c) */
    for (int i = 0; i < 4; i++) {
        unsigned got = 0, t0, t1;
        double mbs;
        fseek(f, 0, SEEK_SET);
        setvbuf(f, NULL, _IONBF, 0);
        t0 = pm_ticks();
        while (got < PM_PROBE_BYTES) {
            size_t n = fread(blk, 1, sz[i], f);
            if (n == 0) break;
            got += (unsigned)n;
        }
        t1 = pm_ticks();
        mbs = t1 > t0 ? (double)got / (1024.0 * 1024.0) / ((double)(t1 - t0) / (double)pm_tick_hz()) : 0.0;
        pm_log_w("sd probe read %u KB per call: %.2f MB/s (%u bytes)", sz[i] / 1024u, mbs, got);
        if (i == 2) rate256 = mbs;
    }
    fclose(f);
    free(blk);
    f = fopen(PM_PROBE_MARK, "wb");
    if (f) { fprintf(f, "probe done\nrate_bps %u\n", (unsigned)(rate256 * 1048576.0)); fclose(f); }
}
