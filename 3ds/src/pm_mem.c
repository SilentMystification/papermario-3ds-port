#include <3ds.h>
#include <string.h>
#include <malloc.h>
#include <stdio.h>
#include <unistd.h>
#include "pm_port.h"
#include "pm_thread.h"

/* O3DS application FCRAM, all of it. N3DS and Azahar can offer more; this
 * build does not take it.
 *   4MB  N64 base RAM. Left free in the newlib heap for the game.
 *  40MB  Cartridge image, one resident copy.
 *  14MB  This port: linearAlloc pool (GPU command buffer, vertices, texture
 *        scratch, audio) plus the netload socket buffer.
 * H03: the pool is the measured need, not a round number. Azahar, 4 maps: linear used minus the texture cache is a constant
 * 7528KB (vertices, command buffer, audio, scratch, render targets). The texture cache budget is 4096KB. Sum 11624KB. The pool
 * adds a margin of 2.7MB for fragmentation from texture churn. A full pool fails a texture, never a boot (pm_tex.c).
 */
#define PM_FCRAM (64u * 1024u * 1024u)
#define PM_OURS  (14u * 1024u * 1024u)
#define PM_LINEAR_FIXED_KB 4968u /* H03 measured 7528, MEM1 command buffer 4096 KB to 1536 KB: minus 2560 */
#define PM_SOC   0x20000u

extern char* fake_heap_start;
extern char* fake_heap_end;
extern u32 __ctru_heap, __ctru_heap_size;
extern u32 __ctru_linear_heap, __ctru_linear_heap_size;

static u8* soc_buf;
static s64 commit_max, commit_cur; /* M02 measurement: what the OS offered before the 64MB cap */
static u32 boot_avail; /* MEM-B v3: avail in __system_allocateHeaps (commit minus image, no cap above 64 MB), KB in the boot memory line */
static u32 soc_size;
static Result soc_rc_alloc = -1;
unsigned pm_soc_alloc_rc(void) { return (unsigned)soc_rc_alloc; }

int pm_started_by_netload(void) {
    const char* p = envGetSystemArgList();
    if (!p) return 0;
    u32 argc = *(const u32*)p;
    const char* arg = p + 4;
    const char* last = NULL;
    for (u32 i = 0; i < argc; i++) {
        if (i == 0 && strncmp(arg, "3dslink:", 8) == 0) return 1;
        last = arg;
        arg += strlen(arg) + 1;
    }
    return last && argc > 1 && strlen(last) == 17 && strncmp(last + 8, "_3DSLINK_", 8) == 0;
}

/* Boot failure before the heap exists: leave a trace on the SD card, then break. The heap, stdio and the log are not up
 * yet, so this opens the SD archive by hand with stack buffers only. Best effort: if the SD is not reachable, only the break happens. */
static void boot_fail(const char* what, u32 a, u32 b, Result rc) {
    char msg[200];
    int n = snprintf(msg, sizeof(msg), "[BOOT FAIL] %s a=%08lx b=%08lx rc=%08lx\n", what, (unsigned long)a, (unsigned long)b, (unsigned long)rc);
    if (R_SUCCEEDED(srvInit())) {
        if (R_SUCCEEDED(fsInit())) {
            Handle fh;
            if (R_SUCCEEDED(FSUSER_OpenFileDirectly(&fh, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""),
                                                    fsMakePath(PATH_ASCII, "/3ds/PaperMario/crash.txt"), FS_OPEN_WRITE | FS_OPEN_CREATE, 0))) {
                u64 size = 0;
                u32 wrote = 0;
                FSFILE_GetSize(fh, &size);
                FSFILE_Write(fh, &wrote, size, msg, (u32)n, FS_WRITE_FLUSH);
                FSFILE_Close(fh);
            }
            fsExit();
        }
        srvExit();
    }
    svcOutputDebugString(msg, n);
    svcBreak(USERBREAK_PANIC);
}

void __system_allocateHeaps(void) {
    Handle reslimit = 0;
    Result rc0 = svcGetResourceLimit(&reslimit, CUR_PROCESS_HANDLE);
    if (R_FAILED(rc0)) boot_fail("svcGetResourceLimit", 0, 0, rc0);
    s64 max_commit = 0, cur_commit = 0;
    ResourceLimitType type = RESLIMIT_COMMIT;
    svcGetResourceLimitLimitValues(&max_commit, reslimit, &type, 1);
    svcGetResourceLimitCurrentValues(&cur_commit, reslimit, &type, 1);
    svcCloseHandle(reslimit);
    commit_max = max_commit;
    commit_cur = cur_commit;

    u32 avail = (u32)(max_commit - cur_commit) & ~0xFFFu;
    /* N3DS: the exheader asks for the 124 MB mode (rsf SystemModeExt), so the commit limit is above 64 MB there and the whole commit
     * goes to the heap (the linear pool PM_OURS stays as it is: the extra memory is malloc heap). On O3DS the commit limit is at most
     * 64 MB (legacy mode ignores the extended mode), so nothing changes there: PM_FCRAM stays the cap for any smaller-mode run. */
    boot_avail = avail;

    /* HW1: socInit needs a memory block in the normal heap area (0x08000000 and up). The linear block is at 0x14000000 and
     * above, so socInit returns e0e01bf5 (invalid address) with a linear buffer. The old code called MEMOP_ALLOC with
     * address 0, which the kernel refuses. This port keeps its heap in the linear block, so the normal heap area is free:
     * allocate the socket buffer there at 0x08000000. The 128 KB come out of the commit before the linear block, as before.
     * Always reserved, not only after a netload, so the livelog switch works from the SD card too. */
    u32 soc = PM_SOC;
    if (avail <= soc + PM_OURS) boot_fail("commit too small", avail, soc + PM_OURS, 0);
    avail -= soc;
    u32 ours = PM_OURS - soc;

    u32 base = 0;
    Result rc1 = svcControlMemory(&base, 0, 0, avail, MEMOP_ALLOC_LINEAR, MEMPERM_READ | MEMPERM_WRITE);
    if (R_FAILED(rc1)) boot_fail("linear alloc of the whole commit", avail, 0, rc1);

    __ctru_linear_heap = base;
    __ctru_linear_heap_size = ours;
    __ctru_heap = base + ours;
    __ctru_heap_size = avail - ours;

    u32 soc_base = 0;
    soc_rc_alloc = svcControlMemory(&soc_base, 0x08000000, 0, soc, MEMOP_ALLOC, MEMPERM_READ | MEMPERM_WRITE);
    if (R_SUCCEEDED(soc_rc_alloc)) {
        soc_buf = (u8*)soc_base;
        soc_size = soc;
    }

    mappableInit(OS_MAP_AREA_BEGIN, OS_MAP_AREA_END);
    fake_heap_start = (char*)__ctru_heap;
    fake_heap_end = fake_heap_start + __ctru_heap_size;
}

/* HW7: after socExit. The 128 KB block is ours (MEMOP_ALLOC at 0x08000000). */
void pm_soc_free(void) {
    u32 out;
    if (soc_buf) svcControlMemory(&out, (u32)soc_buf, 0, soc_size, MEMOP_FREE, 0);
    soc_buf = NULL;
    soc_size = 0;
}

void* pm_soc_buffer(unsigned* size) {
    if (size) *size = soc_size;
    return soc_buf;
}

unsigned pm_heap_bytes(void) { return __ctru_heap_size; }
/* PAUSEDR: free newlib heap in KB (heap size less the sbrk used), for the boot z-buffer line (pm_main.c). */
unsigned pm_heap_free_kb(void) { return (unsigned)((__ctru_heap_size - ((char*)sbrk(0) - (char*)__ctru_heap)) >> 10); }
/* BUDGET3: the one reserve floor (the rest of the game heap that no runtime budget may plan): was a fixed 3458 KB in pm_os.c (ROMFIT). */
unsigned pm_reserve_floor_bytes(void) { return 3458u * 1024u; }

/* MEMGATE: the boot memory line, printed in every mode (pm_log_evt) before the ROM fit check, also when the ROM does not fit.
 * region/used/free: osGetMemRegion* of the APPLICATION region (after __system_allocateHeaps took the whole commit, so free is small).
 * commit: the process commit limit (svcGetResourceLimitLimitValues). image: commit used before the heap alloc (static image plus loader cost).
 * static: __end__ - __start__ rounded up to a page (text, rodata, data, bss of the 3dsx). linear: the linearAlloc pool, soc: the socket block.
 * heap = commit - image - linear - soc (the newlib heap). cap = heap - leave, margin = cap - rom_need. 3ds/tools/memcheck.py checks the
 * same sum from the map before a push (3ds/tools/mem_budget.json). */
extern char __start__[], __end__[];
void pm_mem_boot_line(unsigned need, unsigned leave, unsigned cap) {
    unsigned stat = (((u32)__end__ + 0xFFFu) & ~0xFFFu) - (u32)__start__;
    int margin = ((int)cap - (int)need) >> 10;
    pm_log_evt("mem boot: region %uKB used %uKB free %uKB commit %uKB image %uKB static %uKB linear %uKB soc %uKB heap %uKB rom_need %uKB leave %uKB cap %uKB margin %dKB",
               (unsigned)(osGetMemRegionSize(MEMREGION_APPLICATION) >> 10), (unsigned)(osGetMemRegionUsed(MEMREGION_APPLICATION) >> 10),
               (unsigned)(osGetMemRegionFree(MEMREGION_APPLICATION) >> 10), (unsigned)(commit_max >> 10), (unsigned)(commit_cur >> 10), stat >> 10,
               pm_linear_bytes() >> 10, PM_SOC >> 10, pm_heap_bytes() >> 10, need >> 10, leave >> 10, cap >> 10, margin);
}
unsigned pm_linear_bytes(void) { return __ctru_linear_heap_size; }

unsigned pm_tex_used(void);
unsigned pm_tex_peak(void);
unsigned pm_tex_map_peak_take(unsigned* wmax);
void pm_tex_map_delta(unsigned* o);
void pm_tex_scene_now(unsigned* new_kb, unsigned* kept_kb, unsigned* pct); /* ROOMTEX */
unsigned pm_tex_budget(void);
unsigned pm_tex_fail_count(void);
void pm_tex_map_state(unsigned* out_n, unsigned* out_ev);
void pm_tex_stage_state(unsigned* live_kb, unsigned* freed_kb, unsigned* lost_b);
static unsigned lin_peak; /* highest linear bytes in use seen at a log call */

/* M01 measurement: newlib heap in use, newlib heap free, linear pool free. All bytes read from the OS now. */
/* Memory line for the crash handler. No mallinfo and no linear heap query: the fault may sit inside malloc and hold its lock. */
int pm_mem_crash_line(char* buf, int cap) {
    s64 cur = 0;
    Handle rl = 0;
    ResourceLimitType type = RESLIMIT_COMMIT;
    if (R_SUCCEEDED(svcGetResourceLimit(&rl, CUR_PROCESS_HANDLE))) {
        svcGetResourceLimitCurrentValues(&cur, rl, &type, 1);
        svcCloseHandle(rl);
    }
    return snprintf(buf, (size_t)cap, "[CRASH] mem heap total %uKB sbrk-used %uKB linear pool %uKB commit used %uKB of %uKB\n",
                    pm_heap_bytes() >> 10, (unsigned)((char*)sbrk(0) - (char*)__ctru_heap) >> 10, pm_linear_bytes() >> 10,
                    (unsigned)(cur >> 10), (unsigned)(commit_max >> 10));
}

/* Bottom screen memory rows, 40 bytes each with the NUL. Called at 1 Hz from the game thread: mallinfo takes the malloc lock.
 * Row 0 is the game pool: linear pool plus newlib heap (pm_linear_bytes, pm_heap_bytes), in MB with one decimal. */
static unsigned tenth_mb(u32 bytes) { return (unsigned)((bytes * 10u + (1u << 19)) >> 20); }
/* VRAM low-water mark: the least free VRAM (vramSpaceFree) since the GPU came up. VRAM blocks are never freed, so the
 * minimum is read right after each allocation (pm_vram_note) and at each HUD refresh. */
static unsigned vram_min_kb = 6144u;
static unsigned vram_fail_n; /* VRAM allocation failures since boot */
void pm_vram_note(void) { unsigned f = (unsigned)(vramSpaceFree() >> 10); if (f < vram_min_kb) vram_min_kb = f; }
void pm_vram_alloc_fail(const char* what, unsigned kb) {
    pm_vram_note();
    vram_fail_n++;
    pm_log_e("vram alloc fail %s %u KB (vram free %u KB, vramfree min %u KB)", what, kb, (unsigned)(vramSpaceFree() >> 10), vram_min_kb);
}
unsigned pm_vram_min_kb(void) { return vram_min_kb; }

/* Per-bank accounting. The PICA has two 3072 KB banks: A at 0x1F000000, B at 0x1F300000. vramSpaceFree has no bank
 * argument, so a bank's free space is 3072 KB less the blocks pm registered in it (pm_vram_reg). */
#define VRAM_BANK_KB 3072u
#define VRAM_BANK_B_BASE 0x1F300000u
static unsigned vram_used_b[2]; /* bytes registered per bank */
static unsigned vram_bank_min_kb[2] = { VRAM_BANK_KB, VRAM_BANK_KB };
int pm_vram_bank_of(const void* p) { return (u32)p >= VRAM_BANK_B_BASE ? 1 : 0; }
/* HUDVRAM: the free minimum and the used peak since the last map load (pm_mem_log "map"), both over the two banks. Updated at each
 * register, so they track every change, not only the refresh. */
static unsigned scene_min_kb = 2u * VRAM_BANK_KB, scene_peak_kb;
static unsigned vram_used_kb(void) { return (vram_used_b[0] + vram_used_b[1]) >> 10; }
static void scene_note(void) {
    unsigned u = vram_used_kb(), f = 2u * VRAM_BANK_KB - u;
    if (f < scene_min_kb) scene_min_kb = f;
    if (u > scene_peak_kb) scene_peak_kb = u;
}
void pm_vram_reg(const void* p, unsigned bytes) {
    if (!p) return;
    int b = pm_vram_bank_of(p);
    vram_used_b[b] += bytes;
    unsigned f = VRAM_BANK_KB - (vram_used_b[b] >> 10);
    if (f < vram_bank_min_kb[b]) vram_bank_min_kb[b] = f;
    scene_note();
}
void pm_vram_unreg(const void* p, unsigned bytes) {
    if (!p) return;
    vram_used_b[pm_vram_bank_of(p)] -= bytes;
}
static unsigned bank_free_kb(int b) { return VRAM_BANK_KB - (vram_used_b[b] >> 10); }
unsigned pm_vram_bank_free_kb(int b) { return bank_free_kb(b); } /* VRAM2: the texture cache sizes itself from this at boot (pm_tex.c slab_init) */
void nd_tex_reset(void); /* MDL-5e: nd_tex.c, the descriptor table of the native textures */
void pm_mem_scene_reset(void) { scene_min_kb = 2u * VRAM_BANK_KB - vram_used_kb(); scene_peak_kb = vram_used_kb(); }

/* Row 0 is the pool, row 1 is QTM RAM (empty on the O3DS), row 2 is VRAM, row 3 the scene texture load (ROOMTEX). The first number of each row starts at column 10. */
void pm_mem_hud(char out[4][40]) {
    u32 lin_total = pm_linear_bytes(), heap_total = pm_heap_bytes();
    unsigned spk0 = pm_fs_on ? pm_ticks() : 0u; /* SPK1: cost of the two calls, fsplit only */
    u32 lin_free = (u32)linearSpaceFree();
    unsigned spk1 = pm_fs_on ? pm_ticks() : 0u;
    u32 heap_used = (u32)mallinfo().uordblks;
    if (pm_fs_on) { unsigned spk2 = pm_ticks(); pm_log_hw("spk1 linearfree %u us, mallinfo %u us (Azahar ticks at 268 MHz)", (spk1 - spk0) / 268u, (spk2 - spk1) / 268u); }
    u32 total = lin_total + heap_total;
    u32 free_b = lin_free + (heap_total - heap_used); /* heap free: arena free plus sbrk-left */
    u32 used_b = total - free_b;
    pm_vram_note();
    snprintf(out[0], 40, "MEM  used %4u.%u/%4u.%u MB free %4u.%u",
             tenth_mb(used_b) / 10, tenth_mb(used_b) % 10, tenth_mb(total) / 10, tenth_mb(total) % 10,
             tenth_mb(free_b) / 10, tenth_mb(free_b) % 10);
    { /* QTM row: New 3DS only. used = bytes in real use at the last frame end, peak = the most since boot. */
        extern int pm_qtm_available(void);
        extern void pm_gpu_qtm_fill_get(unsigned* last, unsigned* peak);
        extern unsigned pm_gpu_qtm_fb_bytes(void); /* the framebuffers in QTM (top and bottom blocks), in real use all the time */
        if (pm_qtm_available()) { unsigned fl_, fp_; pm_gpu_qtm_fill_get(&fl_, &fp_); fl_ += pm_gpu_qtm_fb_bytes(); fp_ += pm_gpu_qtm_fb_bytes(); snprintf(out[1], 40, "QTM  used %4u/2048K peak %4u", fl_ >> 10, fp_ >> 10); }
        else out[1][0] = 0;
    }
    { /* VRAM row: all VRAM used (6144 KB total less vramSpaceFree) and the texture cache used / budget, KB. */
        unsigned vf = (unsigned)(vramSpaceFree() >> 10), vused = 6144u > vf ? 6144u - vf : 0u;
        snprintf(out[2], 40, "VRAM used %4u/6144K tex %4u/%4uK", vused, pm_tex_used() >> 10, pm_tex_budget() >> 10);
    }
    { /* ROOM row: the scene texture load since the scene start. new = KB uploaded on a miss, kept = KB of first hits in VRAM; shares by bytes. */
        unsigned rn, rk, rp;
        pm_tex_scene_now(&rn, &rk, &rp);
        snprintf(out[3], 40, "ROOM new  %4uK %3u%% kept %4uK %3u%%", rn, rp, rk, rn + rk ? 100u - rp : 0u);
    }
    static int hud_logged; /* one line per run: proves the refresh ran */
    if (!hud_logged++) pm_log_d("hud mem rows ready: %s | %s | %s | %s", out[0], out[1], out[2], out[3]);
}

/* LOADGAP: the memory rows were computed on the game thread once a second (every 30 steps: mallinfo, linearSpaceFree and vramSpaceFree walk the
 * allocator lists, and the game loop did not hand the next step until they returned: one late step per second in flipfps, wait 3 us at
 * f = 6 mod 30). They are computed on a low priority thread now. The game thread copies the finished rows (pm_mem_hud_get). */
static char mh_rows[4][40];
static volatile unsigned mh_seq; /* odd while the writer copies */
static volatile int mh_stop;
static Thread mh_th;
static void mh_main(void* arg) {
    (void)arg;
    u64 mark = 0;
    unsigned slow_n = 0;
    while (!mh_stop) {
        const u64 now = svcGetSystemTick();
        const u64 step = (u64)pm_opt.hud_ms * CPU_TICKS_PER_MSEC;
        if (!mark || now - mark >= step) {
            char t[4][40];
            memset(t, 0, sizeof t);
            pm_mem_hud(t);
            const unsigned ms = (unsigned)((svcGetSystemTick() - now) / CPU_TICKS_PER_MSEC);
            mark = now;
            mh_seq++;
            __sync_synchronize();
            memcpy(mh_rows, t, sizeof t);
            __sync_synchronize();
            mh_seq++;
            if (ms > 10u && slow_n < 20u) { slow_n++; pm_log_w("hud: memory rows took %u ms (own thread, the game thread no longer waits for them)", ms); }
        }
        svcSleepThread(50000000LL);
    }
}
void pm_mem_hud_start(void) {
    if (mh_th) return;
    mh_stop = 0;
    mh_th = pm_thread_create(mh_main, NULL, 8 * 1024, 0x3F, 1, "memhud");
    if (!mh_th) mh_th = pm_thread_create(mh_main, NULL, 8 * 1024, 0x3F, -2, "memhud");
    if (!mh_th) pm_log_w("hud: no memory row thread, the rows stay empty");
}
void pm_mem_hud_stop(void) {
    if (!mh_th) return;
    mh_stop = 1;
    threadJoin(mh_th, 2000000000ULL);
    threadFree(mh_th);
    mh_th = NULL;
}
/* Game thread: take the last finished rows. A copy in progress leaves the caller's rows as they were. */
void pm_mem_hud_get(char out[4][40]) {
    char t[4][40];
    const unsigned s = mh_seq;
    if (s & 1u) return;
    __sync_synchronize();
    memcpy(t, mh_rows, sizeof t);
    __sync_synchronize();
    if (s != mh_seq) return;
    memcpy(out, t, sizeof t);
}

void pm_mem_log(const char* tag) {
    if (!strcmp(tag, "map")) { pm_mem_scene_reset(); nd_tex_reset(); } /* HUDVRAM: the scene minimum and peak start at each map load. MDL-5e: the texture descriptor table (nd_tex.c, ND_TEX_N entries) starts empty at each map; a full table in the map is flushed (INTERIOR) */
    if (!pm_log_file()) return; /* logging off: no stack walk, no stats formatting */
    if (!strcmp(tag, "map") && pm_debug_has("texmax")) {
        unsigned wmax, pk = pm_tex_map_peak_take(&wmax);
        pm_log_d("texmax %u KB of %u KB before this map load, one frame used %u KB, now %u KB", pk >> 10, pm_tex_budget() >> 10, wmax >> 10, pm_tex_used() >> 10);
        unsigned dl[9];
        pm_tex_map_delta(dl);
        pm_log_d("texmap since last map: hit %u miss %u up %uKB inval %u same %u diff %u evict %u inv_us %u hash_us %u vramfree min %u KB", dl[0], dl[1], dl[2], dl[3], dl[5], dl[6], dl[4], dl[7] / 268, dl[8] / 268, vram_min_kb);
        static unsigned fail_prev; /* sweep420: tex failures since the previous map */
        unsigned sl, evc, fc = pm_tex_fail_count();
        pm_tex_map_state(&sl, &evc);
        pm_log_d("texmap state: slots %u used %uKB evict cum %u tex fail cum %u delta %u vramfree min %u KB", sl, pm_tex_used() >> 10, evc, fc, fc - fail_prev, vram_min_kb);
        { unsigned stl, stf, stlost; pm_tex_stage_state(&stl, &stf, &stlost);
          pm_log_d("texmap linear: used %uKB of %uKB peak %uKB stage live %uKB freed cum %uKB slab lost %u B", (unsigned)((pm_linear_bytes() - linearSpaceFree()) >> 10), pm_linear_bytes() >> 10, lin_peak >> 10, stl, stf, stlost); }
        fail_prev = fc;
    }
    if (!strcmp(tag, "boot")) /* BS1: status line, shown at every log level */
        pm_log_w("memory: linear %uKB, heap %uKB, texture budget %uKB, FCRAM cap %uKB, commit max %uKB cur %uKB avail %uKB", pm_linear_bytes() >> 10, pm_heap_bytes() >> 10, pm_tex_budget() >> 10, PM_FCRAM >> 10,
               (unsigned)(commit_max >> 10), (unsigned)(commit_cur >> 10), boot_avail >> 10);
    if (!strcmp(tag, "boot")) { extern int pm_qtm_available(void); pm_log_w("memory: QTM %s", pm_qtm_available() ? "mapped (2 MiB)" : "absent"); }
    if (!strcmp(tag, "boot"))
        pm_log_d("mem commit limit %uKB used-by-image %uKB offered %uKB cap %uKB", (unsigned)(commit_max >> 10), (unsigned)(commit_cur >> 10),
               (unsigned)((commit_max - commit_cur) >> 10), PM_FCRAM >> 10);
    if (!strcmp(tag, "boot")) { /* SOC buffer: 0 when the 128 KB block was not allocated */
        unsigned sb = 0;
        pm_soc_buffer(&sb);
        pm_log_d("mem SOC buffer %uKB at 0x08000000", sb >> 10);
    }
    unsigned lin_used = pm_linear_bytes() - (unsigned)linearSpaceFree();
    if (strcmp(tag, "boot") && lin_used > lin_peak) lin_peak = lin_used;
    if (!strcmp(tag, "boot"))
        pm_log_d("mem split H03 linear pool %uKB = fixed need %uKB + tex budget %uKB + margin %uKB, heap %uKB", pm_linear_bytes() >> 10,
               PM_LINEAR_FIXED_KB, pm_tex_budget() >> 10, (pm_linear_bytes() >> 10) - PM_LINEAR_FIXED_KB - (pm_tex_budget() >> 10),
               pm_heap_bytes() >> 10);
    else
        pm_log_d("mem %s linear used %uKB peak %uKB texture failures %u", tag, lin_used >> 10, lin_peak >> 10, pm_tex_fail_count());
    if (strcmp(tag, "boot")) pm_vram_note();
    {
        unsigned used = (vram_used_b[0] + vram_used_b[1]) >> 10, fr = (unsigned)(vramSpaceFree() >> 10);
        pm_log_d("vram acct %s: A used %uKB free %uKB min %uKB, B used %uKB free %uKB min %uKB, unaccounted %uKB, fail %u", tag,
                 vram_used_b[0] >> 10, bank_free_kb(0), vram_bank_min_kb[0], vram_used_b[1] >> 10, bank_free_kb(1), vram_bank_min_kb[1],
                 (6144u - fr) > used ? (6144u - fr - used) : 0u, vram_fail_n);
    }
    pm_log_d("mem %s vram free %uKB of %uKB (B7-0) vramfree min %u KB", tag, (unsigned)(vramSpaceFree() >> 10), (unsigned)(6u * 1024u), vram_min_kb); /* the PICA has 6 MB of VRAM */
    struct mallinfo mi = mallinfo();
    pm_log_d("mem %s heap total %uKB used %uKB free-in-arena %uKB sbrk-left %uKB linear total %uKB free %uKB tex-cache %uKB peak %uKB", tag,
           pm_heap_bytes() >> 10, (unsigned)mi.uordblks >> 10, (unsigned)mi.fordblks >> 10,
           (unsigned)(fake_heap_end - (char*)__ctru_heap - mi.arena) >> 10, pm_linear_bytes() >> 10,
           (unsigned)linearSpaceFree() >> 10, pm_tex_used() >> 10, pm_tex_peak() >> 10);
}
