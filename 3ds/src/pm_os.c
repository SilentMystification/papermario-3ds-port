#include <stdio.h>
unsigned pm_reserve_floor_bytes(void); /* BUDGET3: pm_mem.c */
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <3ds/types.h>
#include <3ds/env.h>
#include <3ds/services/apt.h>
#include <3ds/svc.h>
#include <3ds/os.h>
#include "ultra64.h"
#include "nu/nusys.h"
#include "enums.h"
#include "pm_port.h"
#include "pm_tex.h"
#include "pm_au2.h"
#include "rom_remap.h"
#include "pm_romload.h"
#include "pm_romcache.h"
#include "pm_romseg.h"
#include "rom_hot.h"
#include <3ds/synchronization.h>
#include "pm_region.h"
#include "pm_romfind.h"

void osInvalICache(void* addr, s32 nbytes) {
    (void)addr;
    (void)nbytes;
}

/* The R4300 TLB does not exist here. Effect overlays are linked in, so nothing needs mapping. */
void osMapTLB(s32 index, OSPageMask pm, void* vaddr, u32 evenpaddr, u32 oddpaddr, s32 pagesize) {
    (void)index; (void)pm; (void)vaddr; (void)evenpaddr; (void)oddpaddr; (void)pagesize;
}
void osUnmapTLB(s32 index) { (void)index; }
void osUnmapTLBAll(void) {}

void bcopy(const void* src, void* dst, unsigned int n) {
    memcpy(dst, src, n);
}

s32 osTvType = OS_TV_NTSC;
u32 osMemSize = 0x00400000;
OSViMode osViModeNtscLan1;
OSViMode osViModeMpalLan1;

static void* cur_fb;
extern u16 gFrameBuf0[]; /* M01: the real 150KB frame buffer is the fallback, no second 150KB array */
static u8* rom_bytes;
static u32 rom_size;
static int rom_tried;
static const char* rom_used = "papermario.z64"; /* ASSETS11: the ROM path this boot opened (the auto-found name too) */
const char* pm_rom_path(void) { return rom_used; }
static int rom_remap; /* 1: rom_bytes is the packed image (pm_rom_keep), 0: full image */
/* STREAM3: the block holds the resident segments (pm_romseg.c): the hot ROM ranges (rom_hot.h) and the keep ranges in ROM order up to
 * the allocation. A byte outside every segment streams: the block cache (rc, pm_romcache.c) fills its slots from the block and the file. */
static RomSeg* rom_segs;
static unsigned rom_nseg;
static int rcw_on; /* STREAM5: the warm worker runs */
static void rc_warm_main(void* arg);
static RomCache rc;
static int rc_on;
static u8* rc_mem;
#define RC_ASSET_TABLE 0x1E40020u /* ASSET_TABLE_START (below) */
static LightLock rc_lock; /* the cache is read by the game thread and the audio thread */
static unsigned rc_sd_n, rc_sd_bytes, rc_warm_n; /* STREAM10: SD reads of the block gaps (under rc_lock), warm slot loads (under rc_lock) */
static int rc_sd(void* ctx, u32 addr, u8* out, u32 n) { (void)ctx; rc_sd_n++; rc_sd_bytes += n; return pm_rs_file_read(addr, out, n); }
/* a cache slot fill: resident bytes from the block (after the loader has them), the rest from the file */
static int rc_reader(void* ctx, u32 addr, u8* out, u32 n) {
    (void)ctx;
    pm_rs_need(addr, n);
    return rs_read_mixed(rom_segs, rom_nseg, rom_bytes, addr, out, n, rc_sd, NULL) == 0 ? (int)n : -1;
}
static int rc_read_stream(u32 addr, void* out, u32 n) {
    int r;
    LightLock_Lock(&rc_lock);
    r = rc_read(&rc, addr, (u8*)out, n);
    LightLock_Unlock(&rc_lock);
    return r;
}
/* STREAM3: an identity segment table of the packed image (the block is the packed image): the keep ranges, off = packed offset. */
static int rom_identity_segs(void) {
    unsigned k, nk = sizeof(pm_rom_keep) / sizeof(pm_rom_keep[0]);
    RomSeg* sg = (RomSeg*)malloc(nk * sizeof(RomSeg));
    if (!sg) return 0;
    for (k = 0; k < nk; k++) { sg[k].start = pm_rom_keep[k].start; sg[k].len = pm_rom_keep[k].len; sg[k].off = pm_rom_keep[k].packed_off; }
    rom_segs = sg;
    rom_nseg = nk;
    return 1;
}

/* V26: the N64 counts from the reset, so the game's gRandSeed += osGetCount() (main.c) starts the same on every boot and the demo scenes
 * (Bill Blasters fire by RandInt) play the same way. The 3DS tick counts from the console start, so the seed was random per boot.
 * Count from the first call, in the N64 rate (46.875 MHz). A boot salt (the tick since console start) is added unless the switch fixedseed is set. The 32 bit tick wraps every 16 s, enough for deltas of the seed call. */
u32 osGetCount(void) {
    static u32 t0;
    static int started;
    static int fixed;
    static u32 salt;
    static u32 fixed_n;
    u32 t = (u32)svcGetSystemTick(); /* PROF2-1: the game clock, not a measurement read: not in pm_svc_n (the prof csvc self-check) */
    if (!started) { started = 1; t0 = t; fixed = pm_debug_has("fixedseed") || pm_debug_has("det") || pm_opt.fixedseed; salt = fixed ? 0 : t * 2654435761u; /* DET: det implies the fixed seed */ } /* R-SEED: random start seed each boot, the switch fixedseed (tests, golden, smoke) keeps it the same */
    /* BASENOISE: a fixed seed run counts the calls, not the clock. The elapsed term of the clock depends on the boot timing (the gRandSeed += osGetCount() of main.c), and that moved the RNG of the det scenes. Each call still goes on, so osGetTime loops end. */
    if (fixed) return salt + ++fixed_n * 46875u / 60u;
    return salt + (u32)((unsigned long long)(t - t0) * 46875u / 268111u);
}

u32 osVirtualToPhysical(void* addr) {
    u32 p = (u32)(unsigned long)addr;
    if (p >= 0x80000000u && p < 0x80800000u) return p - 0x80000000u;
    return p;
}

void osViSetMode(OSViMode* mode) { (void)mode; }
void osViSetSpecialFeatures(u32 func) { (void)func; }

void* osViGetCurrentFramebuffer(void) {
    return cur_fb ? cur_fb : (void*)gFrameBuf0;
}

void osViSwapBuffer(void* fb) { cur_fb = fb; }

void osCreateMesgQueue(OSMesgQueue* mq, OSMesg* msg, s32 count) {
    if (!mq) return;
    mq->mtqueue = NULL;
    mq->fullqueue = NULL;
    mq->validCount = 0;
    mq->first = 0;
    mq->msgCount = count;
    mq->msg = msg;
}

s32 osSendMesg(OSMesgQueue* mq, OSMesg mesg, s32 block) {
    (void)block;
    if (!mq || mq->msgCount <= 0 || !mq->msg) return -1;
    if (mq->validCount >= mq->msgCount) return -1;
    /* P18: first < msgCount and validCount < msgCount, so one subtract replaces the modulo. Same result. */
    s32 i = mq->first + mq->validCount;
    if (i >= mq->msgCount) i -= mq->msgCount;
    mq->msg[i] = mesg;
    mq->validCount++;
    return 0;
}

s32 osRecvMesg(OSMesgQueue* mq, OSMesg* mesg, s32 block) {
    if (!mq || mq->msgCount <= 0) return -1;
    /* Only the audio manager thread blocks. It gives control back to the game thread until a message arrives. */
    while (mq->validCount <= 0) {
        if (!block || !pm_au_thread_yield()) return -1;
    }
    if (mesg) *mesg = mq->msg[mq->first];
    mq->first = mq->first + 1;
    if (mq->first >= mq->msgCount) mq->first = 0; /* P18: same result as the modulo */
    mq->validCount--;
    return 0;
}

/* The audio thread of the N64 nusys scheduler. nusys itself is not built. */
NUSched nusched = { .retraceCount = 1 }; /* one audio frame per 60 Hz retrace */
static NUScClient* au_client;
static OSThread* au_os_thread;
static void (*au_entry)(void*);
static void* au_arg;
OSPiHandle* nuPiCartHandle;

void osCreateThread(OSThread* t, OSId id, void (*entry)(void*), void* arg, void* sp, OSPri p) {
    (void)sp; (void)p;
    t->id = id;
    if (id == THREAD_ID_AUDIO) {
        au_os_thread = t;
        au_entry = entry;
        au_arg = arg;
    }
}

void osStartThread(OSThread* t) {
    if (t == au_os_thread && au_entry) pm_au_thread_start(au_entry, au_arg);
}

OSIntMask osSetIntMask(OSIntMask m) { return m; }

void nuScAddClient(NUScClient* c, OSMesgQueue* mq, NUScMsg msgType) {
    c->msgQ = mq;
    c->msgType = msgType;
    c->next = nusched.clientList;
    nusched.clientList = c;
    if (msgType & NU_SC_RETRACE_MSG) au_client = c;
}

/* AU1c: the driver role, called on the audio thread from pm_au_thread_yield. nusys is not built: this plays the part of the retrace
 * source, the RSP and the scheduler. Each audio task nuAuMgr submits is finished at once (the work ran in pm_rsp_audio.c). */
int pm_audio_serve(void) {
    int any = 0;
    OSMesg m;
    if (!nusched.audioRequestMQ.msgCount) return 0;
    while (osRecvMesg(&nusched.audioRequestMQ, &m, OS_MESG_NOBLOCK) == 0) {
        NUScTask* t = (NUScTask*)m;
        osSendMesg(t->msgQ, t->msg, OS_MESG_NOBLOCK);
        any = 1;
    }
    return any;
}

static unsigned a_t0;
static int a_in;
int pm_au_tk(void) { static int st = -1; if (st < 0) st = pm_debug_has("audiostat"); return st || pm_ph_on; }
void pm_audio_retrace_send(void) {
    if (!au_client) return;
    if (!nusched.audioRequestMQ.msgCount) {
        osCreateMesgQueue(&nusched.audioRequestMQ, nusched.audioRequestBuf, NU_SC_MAX_MESGS);
        nusched.retraceMsg = NU_SC_RETRACE_MSG;
    }
    a_in = pm_au_tk();
    if (a_in) a_t0 = (unsigned)svcGetSystemTick(); /* PROF2-1: audio thread reads are not game thread reads (pm_svc_n, prof csvc) */
    osSendMesg(au_client->msgQ, (OSMesg)&nusched.retraceMsg, OS_MESG_NOBLOCK);
}

/* The retrace is finished (nuAuMgr is waiting for the next one): add its cost. 268111856 ticks per second on the ARM11. */
void pm_audio_tick_end(void) {
    static unsigned ticks, worst;
    static unsigned long long sum;
    if (!a_in) return;
    a_in = 0;
    unsigned dt = (unsigned)svcGetSystemTick() - a_t0;
    sum += dt;
    if (dt > worst) worst = dt;
    /* L01: every 2 s with the audiostat switch, else every 20 s (S28 reads this line on hardware) */
    if (++ticks == (pm_debug_has("audiostat") ? 120u : 1200u)) {
        pm_log_d("audio cost avg %u us max %u us per 60 Hz tick", (unsigned)((unsigned long long)sum * 1000 / ticks / 268112), (unsigned)((unsigned long long)worst * 1000 / 268112));
        ticks = worst = 0;
        sum = 0;
    }
}

/* BOOT step 0: the debug switch romorder logs the first touch of each 128 KB chunk of the original ROM address space
 * (romorder c<idx> f<frame> t<ms since the ROM open>) from pi_read_raw and pm_rom_ptr. The boot line prints the chunk counts
 * before the first drawn frame and before the title (pm_rom_order_n). Off: one load of ro_on per read. */
#define RO_CHUNKS (PM_ROM_FULL >> 17)
static u32 ro_seen[(RO_CHUNKS + 31) >> 5];
static int ro_on;
static unsigned ro_n;
static u64 ro_t0;
unsigned pm_rom_order_n(void) { return ro_n; }
__attribute__((cold, noinline)) static void ro_touch(u32 addr, u32 len) {
    extern unsigned pm_frame_count(void);
    if (!len || addr >= PM_ROM_FULL) return;
    u32 last = addr + len - 1u;
    if (last >= PM_ROM_FULL) last = PM_ROM_FULL - 1u;
    for (u32 c = addr >> 17; c <= last >> 17; c++) {
        u32 bit = 1u << (c & 31u);
        if (__atomic_fetch_or(&ro_seen[c >> 5], bit, __ATOMIC_RELAXED) & bit) continue;
        __atomic_fetch_add(&ro_n, 1u, __ATOMIC_RELAXED);
        pm_log_d("romorder c%u f%u t%u", (unsigned)c, pm_frame_count(), (unsigned)((svcGetSystemTick() - ro_t0) / (SYSCLOCK_ARM11 / 1000ull)));
    }
}

/* Expected Paper Mario (US 1.0, NMQE) ROM: size, z64 magic, FNV-1a of the first 64 KB. A full SHA1 of 40 MB on the ARM11 would
 * take seconds, the first 64 KB covers the header and the boot code and costs one small read. Measured on the verified ROM
 * (SHA1 3837f44cda784b466c9a2d99df70d77c322b97a0 as in ver/us/checksum.sha1). */
#define ROM_HEAD_BYTES 0x10000u
#define ROM_HEAD_FNV 0x0244636Cu
/* R2: region identity of a ROM. The game code (header 0x3B..0x3E) and the FNV-1a of the first 64 KiB name the region. The CN
 * entry is the iQue dump the port was tested with (ver/ique/baserom.z64 is absent: its sha1 is not the decomp one). */
typedef struct { const char* key; const char* code; u32 fnv; } PmRomIdent;
static const PmRomIdent pm_rom_ident[] = {
    { "US", "NMQE", 0x0244636Cu }, { "PAL", "NMQP", 0x51938C31u }, { "JP", "NMQJ", 0xD5307F66u }, { "CN", "BMQC", 0xFB247ADFu },
};
/* The region key of the ROM head (NULL when no entry matches). */
static const char* pm_rom_region_of(const u8* head, u32 h) {
    for (unsigned i = 0; i < sizeof(pm_rom_ident) / sizeof(pm_rom_ident[0]); i++)
        if (memcmp(head + 0x3B, pm_rom_ident[i].code, 4) == 0 && h == pm_rom_ident[i].fnv) return pm_rom_ident[i].key;
    return NULL;
}

static int rom_fail(FILE* f, const char* msg) {
    if (f) fclose(f);
    pm_fatal_screen(msg);
    return 0;
}

/* SIZE-4: a low-memory message in applet mode (the game started from the home menu, not from the Homebrew Launcher title) names
 * the way to the full memory. memforce (debug switch) takes the applet branch too, so the gate shows the text on Azahar. */
static void low_mem_hint(char* msg, size_t n, int force) {
    unsigned appid = envGetAptAppId();
    pm_log_e("rom: app id %08x, applet %d", appid, (appid != APPID_APPLICATION) || force);
    if (!force && appid == APPID_APPLICATION) return;
    size_t k = strlen(msg);
    snprintf(msg + k, n - k, "\n\nHold R while you start any game to open the Homebrew Launcher with full memory, then start Paper Mario again.");
}

/* ASSETS S4: the lite rom.pak holds the fill blob (ROM bytes of the asset arrays, rom_pack.py --fill) after the packed image. */
#ifdef PM_NOASSET
#include "pm_romfill.h"
#define PAK_FILL_BYTES pm_romfill_blob_bytes
unsigned pm_rom_packed_bytes(void) { return PM_ROM_PACKED; }
#else
#define PAK_FILL_BYTES 0u
#endif

/* Returns 1 when the ROM can be used. On 0 the reason is on the bottom screen and the game must not run. */
int pm_rom_init(void) {
    if (rom_tried) return rom_bytes != NULL;
    rom_tried = 1;
    pm_boot_mark(PMB_ROM_OPEN, 0); /* BOOT-1 */
    ro_on = pm_debug_has("romorder");
    ro_t0 = svcGetSystemTick();
    const char* path = "papermario.z64";
    /* S3: romfs:/rom.pak (3ds/tools/rom_pack.py, the all-in-one build) is the packed image itself (PM_ROM_PACKED bytes, the ranges of
     * pm_rom_keep back to back). When it is in the romfs, the SD ROM is not read. Its header FNV is checked by rom_pack.py at pack time. */
    FILE* pk = fopen("romfs:/rom.pak", "rb");
    FILE* f = pk ? pk : fopen(path, "rb");
    if (!f) f = fopen(path = "baserom.us.z64", "rb");
    /* S9: no ROM under the known names: the ROM folder is scanned for an accepted region (pm_romfind.c, no setting needed) */
    static char found_rom[300];
    if (!f && pm_rom_find_in_dir("sdmc:/3ds/PaperMario", found_rom, sizeof found_rom)) f = fopen(path = found_rom, "rb");
    if (!f) return rom_fail(NULL, "ROM missing. Copy the US Paper Mario ROM to sdmc:/3ds/PaperMario/papermario.z64 (big-endian .z64).");
    rom_used = path;
    if (fseek(f, 0, SEEK_END) != 0) return rom_fail(f, "Cannot read the ROM size. Check the SD card.");
    long sz = ftell(f);
    rewind(f);
    {
        u8* head = (u8*)malloc(ROM_HEAD_BYTES);
        size_t got = head ? fread(head, 1, ROM_HEAD_BYTES, f) : 0;
        char msg[200];
        int bad = 0;
        if (!head || got != ROM_HEAD_BYTES) {
            free(head);
            return rom_fail(f, "Cannot read the ROM header. The file is too small or the SD card failed.");
        }
        u32 magic = ((u32)head[0] << 24) | ((u32)head[1] << 16) | ((u32)head[2] << 8) | head[3];
        u32 h = 2166136261u;
        for (u32 i = 0; i < ROM_HEAD_BYTES; i++) h = (h ^ head[i]) * 16777619u;
        const char* hk = pm_rom_region_of(head, h);
        free(head);
        if (magic == 0x37804012u || magic == 0x40123780u) {
            snprintf(msg, sizeof(msg), "ROM is byte-swapped (.v64 or .n64). Convert it to big-endian .z64.");
            bad = 1;
        } else if (magic != 0x80371240u) {
            snprintf(msg, sizeof(msg), "File is not an N64 ROM (header %08x).", (unsigned)magic);
            bad = 1;
        } else if (!pk && hk && strcmp(hk, PM_REGION_STR) != 0) {
            snprintf(msg, sizeof(msg), "This ROM is %s; this build is %s. Use the %s ROM or the %s build.", hk, PM_REGION_STR, PM_REGION_STR, hk);
            bad = 1;
        } else if (sz != (long)(pk ? PM_ROM_PACKED + PAK_FILL_BYTES : PM_ROM_FULL)) {
            snprintf(msg, sizeof(msg), "ROM size is %ld bytes, expected %u. Use the US 1.0 ROM.", sz, (unsigned)(pk ? PM_ROM_PACKED + PAK_FILL_BYTES : PM_ROM_FULL));
            bad = 1;
        } else if (!pk && h != ROM_HEAD_FNV) {
            snprintf(msg, sizeof(msg), "Wrong ROM version (header check %08x). Use the US 1.0 ROM.", (unsigned)h);
            bad = 1;
        }
        if (bad) return rom_fail(f, msg);
        rewind(f);
    }
    /* M01: keep only the ranges in pm_rom_keep, packed back to back. Offsets the game uses stay the original ones. */
    int can_pack = pk || (sz == (long)PM_ROM_FULL && !pm_debug_has("romfull"));
    unsigned need = can_pack ? PM_ROM_PACKED : (unsigned)sz;
    /* ROMFIT: heap left for the game after packed ROM alloc (3584KB was 94KB short of PM_ROM_PACKED on O3DS). */
    unsigned leave = pm_reserve_floor_bytes(); /* BUDGET3: one floor for every runtime budget (pm_mem.c) */
    unsigned heap = pm_heap_bytes();
    unsigned cap = rs_block_cap(heap, leave);
    int memforce = pm_debug_has("memforce"); /* SIZE-4 gate: the low memory path with the applet hint */
    if (memforce) cap = 0;
    { /* STREAM10 debug only: romcap=<KB> lowers the block cap, so the plan streams on a machine with a big heap (the 48 MB case). */
        extern int pm_debug_value(const char* key, char* out, unsigned n);
        char rcv[16];
        if (pm_debug_value("romcap", rcv, sizeof rcv)) {
            unsigned rkb = (unsigned)atoi(rcv) * 1024u;
            if (rkb < cap) cap = rkb;
        }
    }
    pm_mem_boot_line(need, leave, cap); /* MEMGATE: every mode, before the fit check */
    /* BOOT: the whole image is allocated here (a ROM that does not fit stops the game here) and streamed from the SD card by
     * pm_romload.c while the game starts. Every reader calls pm_rs_need first. */
    /* STREAM2: the SD probe runs before the stream: its rate sets the piece size and the cache of this boot (a first boot only). */
    if (can_pack && !pk) { extern void pm_sd_probe(void); pm_sd_probe(); }
    /* STREAM2 plan: the packed image is resident up to the budget less the cache; the rest of the keep ranges streams. */
    unsigned piece = 0, nslots = 0, cache_bytes = 0, resident = need;
    int streamed = 0;
    if (can_pack && !pk) { /* STREAM9: the plan is pure (pm_romseg.c rs_plan, host unit romboot) */
        piece = pm_rs_piece_boot();
        nslots = rs_cache_slots(piece);
        cache_bytes = nslots * piece;
        resident = rs_plan(cap, need, cache_bytes, &streamed);
    }
    unsigned alloc = streamed ? resident : need;
    char nomem[320];
    snprintf(nomem, sizeof(nomem), "Not enough memory for the ROM: need %u MB, free %u MB", (need + 0xFFFFFu) >> 20, cap >> 20);
    if (alloc == 0 || alloc > cap) { low_mem_hint(nomem, sizeof(nomem), memforce); return rom_fail(f, nomem); }
    /* STREAM3: the resident segments (hot first, then the keep ranges in ROM order) fill the block; a hot set that does not fit stops the game */
    RomSeg* segs = NULL;
    unsigned nsegs = 0;
    u32 used = alloc, hot_used = 0;
    if (!pk) {
        unsigned nkseg = can_pack ? (unsigned)(sizeof(pm_rom_keep) / sizeof(pm_rom_keep[0])) : 1u;
        RomSeg* kseg = (RomSeg*)malloc(nkseg * sizeof(RomSeg));
        unsigned cap_s = rs_cap(nkseg, PM_ROM_HOT_N); /* STREAM9: the bound (pm_romseg.h) */
        segs = (RomSeg*)malloc(cap_s * sizeof(RomSeg));
        int ns = -1;
        if (kseg && segs) {
            if (can_pack) {
                for (unsigned k = 0; k < nkseg; k++) { kseg[k].start = pm_rom_keep[k].start; kseg[k].len = pm_rom_keep[k].len; kseg[k].off = 0; }
            } else {
                kseg[0].start = 0; kseg[0].len = (u32)sz; kseg[0].off = 0;
            }
            ns = rs_build(segs, cap_s, kseg, nkseg, (const uint32_t (*)[2])pm_rom_hot, PM_ROM_HOT_N, alloc, &used, &hot_used);
        }
        free(kseg);
        if (ns < 0) { free(segs); low_mem_hint(nomem, sizeof(nomem), memforce); return rom_fail(f, "Not enough memory for the hot ROM data (the hot set is larger than the budget)."); }
        nsegs = (unsigned)ns;
    }
    u8* block = (u8*)memalign(16, (size_t)(pk ? alloc : used));
    if (!block) { free(segs); low_mem_hint(nomem, sizeof(nomem), memforce); return rom_fail(f, nomem); }
    if (pk) {
        /* S3: the packed image from romfs:/rom.pak is read whole, no SD stream. Readers see pm_rs_all = 1 (the image is complete). */
        size_t got = fread(block, 1, need, f);
        fclose(f);
        if (got != need) { free(block); return rom_fail(NULL, "Cannot read rom.pak. Rebuild the package with rom_pack.py."); }
        rom_size = PM_ROM_FULL;
        rom_remap = 1;
        rom_bytes = block;
        if (!rom_identity_segs()) { free(block); return rom_fail(NULL, "No memory for the ROM segments."); }
        __atomic_store_n(&pm_rs_all, 1, __ATOMIC_RELEASE);
        pm_boot_mark(PMB_ROM_READ, need);
        pm_log_w("rom resident %uKB of %uKB (packed, rom.pak)", need >> 10, (unsigned)(PM_ROM_FULL >> 10));
        pm_log_w("rom mode: RAM resident %.2f MB", (float)need / 1048576.f);
        return 1;
    }
    fclose(f);
    _Static_assert(sizeof(PmRsSeg) == sizeof(pm_rom_keep[0]), "PmRsSeg is PmRomSeg");
    rom_size = (u32)sz;
    rom_remap = can_pack;
    rom_segs = segs;
    rom_nseg = nsegs;
    rom_bytes = block;
    if (streamed) {
        rc_mem = (u8*)malloc(cache_bytes);
        if (!rc_mem || rc_init(&rc, rc_mem, piece, nslots, rom_size, rc_reader, NULL) != 0) {
            free(rc_mem); rc_mem = NULL; free(block);
            return rom_fail(NULL, nomem);
        }
        LightLock_Init(&rc_lock);
        rc_on = 1;
        rcw_on = pm_rs_worker_start(rc_warm_main, "rc_warm"); /* STREAM5: the warm worker */
        if (!rcw_on) pm_log_w("rom cache: no warm thread, the map and sample warms are off");
    }
    if (!pm_rom_stream_start(path, block, rom_size, (const PmRsSeg*)rom_segs, rom_nseg, 0xFFFFFFFFu)) {
        free(block);
        return rom_fail(NULL, "Cannot read the ROM. Check the SD card.");
    }
    pm_boot_mark(PMB_ROM_READ, used); /* BOOT-1: the stream started */
    pm_log_w("rom resident %uKB of %uKB%s, cap %uKB, margin %uKB, streamed %uKB, hot %uKB in %u segments, cache %uKB (%u slots of %uKB)",
             used >> 10, rom_size >> 10, can_pack ? " (packed)" : "", cap >> 10, (cap - used) >> 10, (need - used) >> 10, hot_used >> 10,
             nsegs, cache_bytes >> 10, nslots, piece >> 10);
    pm_log_w("rom mode: RAM resident %.2f MB", (float)need / 1048576.f);
    pm_log_d("ram n64 4MB, rom %uMB, port %uMB", (need + 0xFFFFF) >> 20, pm_linear_bytes() >> 20);
    return 1;
}

/* R01: a ROM read that no real asset makes. Logged once per address through the non-blocking log. With the debug switch
 * romstrict it also stops the program (pm_fatal_stop: FATAL line, [CRASH] line, svcBreak), so the run script stops.
 * Placeholder ROM symbols (icon_ROM_START was 1, H04) show up here as a tiny offset. */
static void rom_suspect(const char* why, u32 addr, u32 n, u32 req, u32 size) {
    static u32 seen[512];
    static unsigned cnt;
    for (unsigned i = 0; i < cnt; i++)
        if (seen[i] == addr) return;
    if (cnt < 512) seen[cnt++] = addr;
    pm_log_w("ROM READ %s %08x n %u (req %08x n %u)", why, addr, n, req, size);
}

/* ROMKEEP: a read in a dropped range is counted, not logged per read. pm_rom_drop_stat prints the count of each 300 frames.
 */
static u32 rom_drop_n, rom_drop_b, rom_drop_all;
static void rom_drop_count(u32 addr, u32 n, u32 req, u32 size) {
    __atomic_fetch_add(&rom_drop_n, 1, __ATOMIC_RELAXED);
    __atomic_fetch_add(&rom_drop_b, n, __ATOMIC_RELAXED);
}
void pm_rom_drop_stat(void) {
    u32 n = __atomic_exchange_n(&rom_drop_n, 0, __ATOMIC_RELAXED), b = __atomic_exchange_n(&rom_drop_b, 0, __ATOMIC_RELAXED);
    rom_drop_all += n;
    pm_log_d("romdrop 300 frames: reads %u bytes %u total %u", n, b, rom_drop_all);
}

/* HW3: both tables are generated sorted and without overlap (121 entries each). A read used to scan all 242 entries. The binary
 * search gives the same n and the same offset. pm_rom_sorted is checked once; an unsorted table keeps the linear scan. */
static int pm_rom_sorted = -1;
static void rom_check_sorted(void) {
    int ok = 1;
    unsigned i, nk = sizeof(pm_rom_keep) / sizeof(pm_rom_keep[0]), nd = sizeof(pm_rom_drop) / sizeof(pm_rom_drop[0]);
    for (i = 0; i + 1 < nk; i++) if (pm_rom_keep[i].start + pm_rom_keep[i].len > pm_rom_keep[i + 1].start) ok = 0;
    for (i = 0; i + 1 < nd; i++) if (pm_rom_drop[i].end > pm_rom_drop[i + 1].start) ok = 0;
    for (i = 0; i < nd; i++) if (pm_rom_drop[i].start >= pm_rom_drop[i].end) ok = 0;
    pm_rom_sorted = ok;
    if (!ok) pm_log_e("rom_remap tables are not sorted, linear scan");
}
/* First drop entry with end > addr, or nd. */
static unsigned rom_drop_first(u32 addr) {
    unsigned lo = 0, hi = sizeof(pm_rom_drop) / sizeof(pm_rom_drop[0]);
    while (lo < hi) {
        unsigned m = (lo + hi) >> 1;
        if (pm_rom_drop[m].end > addr) hi = m; else lo = m + 1;
    }
    return lo;
}
/* Index of the keep entry that holds addr, or -1. */
static int rom_keep_find(u32 addr) {
    int lo = 0, hi = (int)(sizeof(pm_rom_keep) / sizeof(pm_rom_keep[0])) - 1;
    while (lo <= hi) {
        int m = (lo + hi) >> 1;
        if (addr < pm_rom_keep[m].start) hi = m - 1;
        else if (addr >= pm_rom_keep[m].start + pm_rom_keep[m].len) lo = m + 1;
        else return m;
    }
    return -1;
}

static void pi_read_raw(u32 rom_addr, void* buf, u32 size) {
    if (!buf || !size) return;
    if ((unsigned)buf < 0x00100000u) {
        static int once;
        if (!once) {
            once = 1;
            pm_log_d("dma skip rom %08x buf %08x n %u", rom_addr, (unsigned)buf, size);
        }
        return;
    }
    if (!rom_tried) pm_rom_init();
    PH_PUSH(PH_ROM);
    if (!pm_on_audio()) { PH_ADD(C_ROMN, 1); PH_ADD(C_ROMB, size); } /* AU1c: the counters belong to the game thread */
    if (rom_addr < 0x1000u) rom_suspect("AT TINY OFFSET", rom_addr, size, rom_addr, size);
    if (__builtin_expect(ro_on, 0)) ro_touch(rom_addr, size);
    /* Walk the request over the original offsets. A byte in a dropped range is a hard error. */
    u8* out = (u8*)buf;
    u32 left = size, addr = rom_addr;
    while (left) {
        u32 n = left;
        if (addr >= rom_size) {
            rom_suspect("PAST END OF ROM", addr, left, rom_addr, size);
            memset(out, 0, left);
            break;
        }
        if (n > rom_size - addr) n = rom_size - addr;
        int dropped = 0;
        if (pm_rom_sorted < 0) rom_check_sorted();
        if (pm_rom_sorted) {
            unsigned i = rom_drop_first(addr);
            if (i < sizeof(pm_rom_drop) / sizeof(pm_rom_drop[0])) {
                u32 ds = pm_rom_drop[i].start, de = pm_rom_drop[i].end;
                if (addr >= ds) { dropped = 1; if (n > de - addr) n = de - addr; }
                else if (ds < addr + n) n = ds - addr;
            }
        } else
        for (unsigned i = 0; i < sizeof(pm_rom_drop) / sizeof(pm_rom_drop[0]); i++) {
            u32 ds = pm_rom_drop[i].start, de = pm_rom_drop[i].end;
            if (addr >= ds && addr < de) { dropped = 1; if (n > de - addr) n = de - addr; }
            else if (ds > addr && ds < addr + n) n = ds - addr;
        }
        if (dropped) rom_drop_count(addr, n, rom_addr, size);
        if (dropped && !pm_debug_has("romfull")) {
            memset(out, 0, n);
        } else if (rom_bytes) {
            int si = rs_find(rom_segs, rom_nseg, addr);
            if (si >= 0) {
                /* a resident segment: the block (the file before the loader has it) */
                u32 off = rom_segs[si].off + (addr - rom_segs[si].start);
                if (n > rom_segs[si].start + rom_segs[si].len - addr) n = rom_segs[si].start + rom_segs[si].len - addr;
                if (__builtin_expect(!__atomic_load_n(&pm_rs_all, __ATOMIC_ACQUIRE), 0) && pm_rs_read_direct(addr, out, n)) {
                    /* BOOT: the stream has not reached these bytes: read from the file, exact size */
                } else {
                    pm_rs_need(addr, n); /* BOOT: the chunks of these bytes are in RAM */
                    memcpy(out, rom_bytes + off, n);
                }
            } else {
                /* streamed: up to the next resident segment, through the block cache */
                u32 nx = rs_next(rom_segs, rom_nseg, addr);
                if (n > nx - addr) n = nx - addr;
                if (!rc_on || rc_read_stream(addr, out, n) != 0) { pm_log_e("rom cache: read %08x n %u failed", addr, n); memset(out, 0, n); }
            }
        } else {
            memset(out, 0, n); /* no resident ROM: pm_rom_init stopped the game */
        }
        out += n; addr += n; left -= n;
    }
    if (!pm_on_audio()) pm_tex_invalidate(buf, size); /* AU1c: the audio thread reads sound data, never a texture. The cache belongs to core 0. */
    PH_POP();
}

/* STREAM5: the helpers for the sample and the map warm (prefetch and render threads). All cache calls take rc_lock, one SD slot per lock
 * hold, so the render thread waits at most one slot read (piece bytes at the SD rate) behind a warm. A resident image (rc_on 0): no-ops. */
int pm_rom_streams(void) { return rc_on; }
void pm_rom_copy(unsigned addr, void* out, unsigned n) { pi_read_raw(addr, out, n); } /* any range: resident copy, cache, or SD */
#define RCW_N 64u
static u32 rcw_r[RCW_N][2];
static unsigned rcw_n;
static volatile int rcw_pending;
/* Pin the slots of the sample ranges r[0..n) that stream (a resident range needs no slot). Replaces the pins of the last call. */
void pm_rom_pin_set(const unsigned (*r)[2], unsigned n) {
    unsigned i;
    if (!rc_on) return;
    LightLock_Lock(&rc_lock);
    rc_unpin_all(&rc);
    LightLock_Unlock(&rc_lock);
    for (i = 0; i < n; i++) {
        u32 a, e = r[i][0] + r[i][1];
        int resident = 0;
        if (rom_segs) { int si = rs_find(rom_segs, rom_nseg, r[i][0]); resident = si >= 0 && r[i][0] + r[i][1] <= rom_segs[si].start + rom_segs[si].len; }
        if (resident) continue;
        for (a = r[i][0] & ~(rc.slot_bytes - 1u); a < e; a += rc.slot_bytes) {
            LightLock_Lock(&rc_lock);
            if (rc_pin(&rc, a) != 0) { LightLock_Unlock(&rc_lock); break; } /* no more pinnable slots: the rest is read on demand */
            LightLock_Unlock(&rc_lock);
        }
    }
}
/* Protect the slots of the ranges r[0..n) (the current map and its exits) and queue them for the warm worker. The protect list is set
 * here, before the worker reads anything. */
void pm_rom_warm_post(const unsigned (*r)[2], unsigned n) {
    unsigned i;
    if (!rc_on || !rcw_on) return;
    if (n > RCW_N) n = RCW_N;
    LightLock_Lock(&rc_lock);
    rc_protect_clear(&rc);
    for (i = 0; i < n; i++) {
        rcw_r[i][0] = r[i][0]; rcw_r[i][1] = r[i][1];
        rc_protect(&rc, r[i][0], r[i][1]);
    }
    rcw_n = n;
    __atomic_store_n(&rcw_pending, 1, __ATOMIC_RELEASE);
    LightLock_Unlock(&rc_lock);
}
/* STREAM10: one warn line at the end of each map load (streamed boots only): the block cache counters since boot. hits: game reads served
 * by a slot. misses: slot loads of the game thread (pins included). warm: slot loads of the warm worker. sd_reads and sd_kb: block gap reads from the file. */
void pm_rom_stream_log(void) {
    unsigned h, m, w, sdn, sdb;
    if (!rc_on) return;
    LightLock_Lock(&rc_lock);
    h = rc.hits; m = rc.misses - rc_warm_n; w = rc_warm_n; sdn = rc_sd_n; sdb = rc_sd_bytes;
    LightLock_Unlock(&rc_lock);
    pm_log_w("romcache: hits %u misses %u warm %u sd_reads %u sd_kb %u", h, m, w, sdn, sdb >> 10);
}
/* The warm worker: loads the queued ranges slot by slot (rc_warm never evicts a protected or pinned slot). Lowest priority. */
static void rc_warm_main(void* arg) {
    (void)arg;
    for (;;) {
        if (__atomic_load_n(&rcw_pending, __ATOMIC_ACQUIRE)) {
            u32 r[RCW_N][2];
            unsigned i, n;
            LightLock_Lock(&rc_lock);
            n = rcw_n;
            memcpy(r, rcw_r, sizeof(r[0]) * n);
            __atomic_store_n(&rcw_pending, 0, __ATOMIC_RELEASE);
            LightLock_Unlock(&rc_lock);
            for (i = 0; i < n; i++) {
                u32 a, e = r[i][0] + r[i][1];
                for (a = r[i][0] & ~(rc.slot_bytes - 1u); a < e; a += rc.slot_bytes) {
                    LightLock_Lock(&rc_lock);
                    { u32 m0 = rc.misses; rc_warm(&rc, a, rc.slot_bytes); rc_warm_n += rc.misses - m0; }
                    LightLock_Unlock(&rc_lock);
                }
            }
        } else {
            svcSleepThread(2000000LL);
        }
    }
}

/* BOOT2 (fix a): au_read_rom while the stream runs: the exact n bytes from the file (pm_rs_read_direct), not the 128 KB chunks that
 * pm_rom_ptr would make ready. 1: out holds the bytes. 0: the caller uses pm_rom_ptr (stream done, no resident image, a dropped range,
 * or the chunks are ready: pm_rs_read_direct returns 0 then). Same bytes as pi_read_raw's direct path. */
int pm_rom_read_exact(unsigned addr, void* out, unsigned n) {
    if (__builtin_expect(__atomic_load_n(&pm_rs_all, __ATOMIC_ACQUIRE), 1) || !rom_bytes || !n) return 0;
    for (unsigned i = 0; i < sizeof(pm_rom_drop) / sizeof(pm_rom_drop[0]); i++)
        if (addr < pm_rom_drop[i].end && addr + n > pm_rom_drop[i].start) return 0;
    return pm_rs_read_direct(addr, out, n);
}

/* HW3: pointer to len bytes of the resident ROM image at ROM address addr, or NULL (no resident image, dropped range, range not in one
 * kept block). The bytes are raw big-endian ROM bytes, without the swaps nuPiReadRom does. Read only. */
const unsigned char* pm_rom_ptr(unsigned addr, unsigned len) {
    if (!rom_tried) pm_rom_init();
    if (!rom_bytes || !len || addr >= rom_size || len > rom_size - addr) return NULL;
    if (__builtin_expect(ro_on, 0)) ro_touch(addr, len);
    for (unsigned i = 0; i < sizeof(pm_rom_drop) / sizeof(pm_rom_drop[0]); i++)
        if (addr < pm_rom_drop[i].end && addr + len > pm_rom_drop[i].start) return NULL;
    /* STREAM3: a pointer only into one resident segment; a range that streams (or straddles) gives NULL, the caller copies or skips */
    int si = rs_find(rom_segs, rom_nseg, addr);
    if (si < 0 || addr + len > rom_segs[si].start + rom_segs[si].len) return NULL;
    pm_rs_need(addr, len); /* BOOT: the chunks of these bytes are in RAM */
    return rom_bytes + rom_segs[si].off + (addr - rom_segs[si].start);
}

/* The map asset table (28-byte entries, see AssetHeader in src/world/world.c) is read by the real load_asset_by_name and
 * get_asset_offset as native u32 fields. The ROM stores them big-endian, so swap the three u32 fields of each entry that
 * lies inside the table. Asset data is not touched. */
#define ASSET_TABLE_START 0x1E40020u
#define ASSET_ENTRY_SIZE 0x1Cu
void pm_walk_drain(const char* why); /* nd_walk.c, CORE2-3b */
/* TEXKEY2: the build-time palette fix of the map texture archives (3ds/tools/texkey_bake.py -> texkey_patch.h, sorted by ROM address).
 * Each record is 2 big endian bytes at addr. The bytes that fall in [rom_addr, rom_addr + size) are replaced. Binary search, no table walk. */
#include "texkey_patch.h"
static void tk_patch_apply(u32 rom_addr, u8* buf, u32 size) {
    unsigned lo = 0, hi = TK_PATCH_N;
    u32 end = rom_addr + size;
    while (lo < hi) {
        unsigned m = (lo + hi) >> 1;
        if (tk_patch[m].addr + 2u <= rom_addr) lo = m + 1;
        else hi = m;
    }
    for (unsigned i = lo; i < TK_PATCH_N && tk_patch[i].addr < end; i++) {
        for (u32 k = 0; k < 2; k++) {
            u32 a = tk_patch[i].addr + k;
            if (a >= rom_addr && a < end) buf[a - rom_addr] = (u8)(k ? tk_patch[i].val & 255u : tk_patch[i].val >> 8);
        }
    }
}
/* QTMBUF: 1 when rom_read of [a, a+n) returns the raw ROM bytes unchanged: no TEXKEY2 record, no S19b swap range and no
 * asset table word. pm_rom_ptr gives the same bytes then. Placed here: it needs tk_patch and the search of tk_patch_apply. */
int pm_rom_plain(unsigned a, unsigned n) {
    u32 end = a + n;
    unsigned lo = 0, hi = TK_PATCH_N;
    while (lo < hi) {
        unsigned m = (lo + hi) >> 1;
        if (tk_patch[m].addr + 2u <= a) lo = m + 1;
        else hi = m;
    }
    if (lo < TK_PATCH_N && tk_patch[lo].addr < end) return 0;
    for (unsigned i = 0; i < sizeof(pm_rom_swap16) / sizeof(pm_rom_swap16[0]); i++)
        if (pm_rom_swap16[i].start < end && pm_rom_swap16[i].end > a) return 0;
    if (a < ASSET_TABLE_START + 0x20000u && end > ASSET_TABLE_START) return 0;
    return 1;
}
const void* pm_rr_ptr[18]; unsigned pm_rr_stamp[18], pm_rr_race; /* ROMDR race census: free-entry raster reads, see pm_tex.c load_impl */
unsigned pm_rom_lg_n; /* STEPX */
unsigned pm_rom_lg_b; /* STEPX2 */
unsigned pm_rom_spr_n; /* STEPX */
void* pm_rom_caller; /* DRAINC: the caller of the last nuPiReadRom (the drain census key) */
static void rom_read(u32 rom_addr, void* buf, u32 size, int drain) { /* ROMDR: drain 0 only for a target the walker cannot read now */
    static u32 table_bytes;
    if (!pm_on_audio()) { pm_rom_lg_n++; pm_rom_lg_b += size; } /* STEPX, STEPX2: every non-audio read, drain or not */
    if (drain && !pm_on_audio()) { /* CORE2-3b: a ROM read writes RAM that the last walk may have read */
        unsigned dt0 = pm_xf.on ? pm_ticks() : 0u;
        pm_walk_read("rom", pm_walk_stamp()); /* MTX1: the reader entries only */
        if (pm_xf.on) pm_xf.rdw_t += pm_ticks() - dt0; /* DOORHITCH */
    }
    pi_read_raw(rom_addr, buf, size);
    if (pm_xf.on && !pm_on_audio()) { pm_xf.rom_n++; pm_xf.rom_b += size; } /* MAPX-1 */
    if (!buf || !size || (unsigned)buf < 0x00100000u) return;
    tk_patch_apply(rom_addr, (u8*)buf, size); /* TEXKEY2 */
    /* S19b: s16 data (Lava Piranha animation scripts). The ROM is big-endian, the reader wants native s16.
     * A read starts and ends on an even offset (dma_copy chunks and the segment bounds are even). */
    for (unsigned i = 0; i < sizeof(pm_rom_swap16) / sizeof(pm_rom_swap16[0]); i++) {
        u32 s = pm_rom_swap16[i].start, e = pm_rom_swap16[i].end;
        u32 from = rom_addr > s ? rom_addr : s, to = rom_addr + size < e ? rom_addr + size : e;
        for (u32 a = from; a + 1 < to; a += 2) {
            u8* f = (u8*)buf + (a - rom_addr), t0 = f[0];
            f[0] = f[1]; f[1] = t0;
        }
    }
    if (table_bytes == 0) {
        u8 b[4];
        pi_read_raw(ASSET_TABLE_START + 0x10, b, 4);
        table_bytes = ((u32)b[0] << 24) | ((u32)b[1] << 16) | ((u32)b[2] << 8) | b[3];
    }
    if ((rom_addr & 3) == 0 && (size & 3) == 0 && rom_addr < ASSET_TABLE_START + table_bytes && rom_addr + size > ASSET_TABLE_START) {
        /* dma_copy reads in chunks, so decide per word from its offset in the table. */
        u32 i;
        for (i = 0; i < size; i += 4) {
            u32 w = rom_addr + i;
            u32 field = (w - ASSET_TABLE_START) % ASSET_ENTRY_SIZE;
            if (w >= ASSET_TABLE_START && w < ASSET_TABLE_START + table_bytes && field >= 0x10) {
                u8* f = (u8*)buf + i;
                u8 t0 = f[0], t1 = f[1];
                f[0] = f[3]; f[1] = f[2]; f[2] = t1; f[3] = t0;
            }
        }
    }
    if (PMDL("romtrace")) {
        /* M01 evidence: address, size, FNV-1a of the bytes the game gets. Own buffered file: pm_log fsyncs every line. */
        static FILE* tr;
        static unsigned lines;
        if (!tr) tr = fopen(pm_debug_has("romfull") ? "romtrace_full.txt" : "romtrace_pack.txt", "w");
        u32 h = 2166136261u;
        for (u32 i = 0; i < size; i++) h = (h ^ ((u8*)buf)[i]) * 16777619u;
        if (tr) {
            fprintf(tr, "%08x %u %08x\n", rom_addr, size, h);
            if ((++lines & 63) == 0) fflush(tr);
        }
    }
}
void nuPiReadRom(u32 rom_addr, void* buf, u32 size) { pm_rom_caller = __builtin_return_address(0); /* DRAINC */ rom_read(rom_addr, buf, size, 1); }
void nuPiReadRomOwn(u32 rom_addr, void* buf, u32 size) { rom_read(rom_addr, buf, size, 0); } /* ROMDR: a free player raster cache entry (101b90_len_8f0.c) */

s32 osPiStartDma(OSIoMesg* mb, s32 priority, s32 direction, u32 devAddr, void* vAddr, u32 nbytes, OSMesgQueue* mq) {
    (void)priority;
    if (direction == OS_READ) nuPiReadRom(devAddr, vAddr, nbytes);
    if (mq) osSendMesg(mq, (OSMesg)mb, OS_MESG_NOBLOCK);
    return 0;
}

s32 osEPiStartDma(OSPiHandle* handle, OSIoMesg* mb, s32 direction) {
    (void)handle;
    if (direction == OS_READ) nuPiReadRom(mb->devAddr, mb->dramAddr, mb->size);
    if (mb->hdr.retQueue) osSendMesg(mb->hdr.retQueue, (OSMesg)mb, OS_MESG_NOBLOCK);
    return 0;
}

s32 osAiSetFrequency(u32 hz) {
    pm_audio_post(NULL, 0, (unsigned)hz);
    return (s32)hz;
}

s32 osAiSetNextBuffer(void* buf, u32 nbytes) {
    if (pm_au2_active) { /* AU2: the render thread posts it after it rendered the frame (queue order). BENCHRACE: always emitted, idle or busy render thread: the command count (audiohash) must not depend on the render thread's progress under load. */
        AuCmd c = { AUC_POST };
        c.v0 = (s32)(uintptr_t)buf;
        c.v1 = (s32)nbytes;
        pm_au2_emit(&c);
        pm_au2_commit();
        return 0;
    }
    pm_audio_post(buf, (unsigned)nbytes, 0);
    return 0;
}

u32 osAiGetLength(void) { return pm_audio_pending(); }
u32 osAiGetStatus(void) { return 0; }

/* N64 flash save chip (fio.c). OS-level shim: the 128 KB chip is an array backed by save.flash next to the ROM on the SD card
 * (page = 128 bytes, sector = 128 pages = 16 KB, erased bytes are 0xFF). No game logic. Debug switch `freshsave` starts
 * with an erased chip and overwrites the file. Every call completes its message queue like the OS would. */
#define FLASH_PAGE 128u
#define FLASH_SECTOR (128u * FLASH_PAGE)
#define FLASH_SIZE (8u * FLASH_SECTOR)
static u8 flash_mem[FLASH_SIZE];
static int flash_ready;
static const void* flash_wr_src;

/* HW2: the SD file work is in pm_flash.c (thread on core 1). SAVESAFE: the page and sector changes go through pm_flash_put and
 * pm_flash_fill, which change flash_mem under the flash lock. */
static void flash_selftest(void);
s32 osFlashWriteArray(u32 pageNum);
s32 osFlashSectorErase(u32 pageNum);

static void flash_init(void) {
    FILE* f;
    size_t n = 0;
    int loaded = 0;
    if (flash_ready) return;
    flash_ready = 1;
    pm_flash_attach(flash_mem, sizeof(flash_mem));
    memset(flash_mem, 0xFF, sizeof(flash_mem));
    if (!pm_debug_has("freshsave")) {
        /* SAVESAFE: a complete save.flash.tmp is newer than save.flash (the write was cut before the rename, or the rename failed). A cut
         * tmp is short and is not used. */
        f = fopen("save.flash.tmp", "rb");
        if (f) {
            n = fread(flash_mem, 1, sizeof(flash_mem), f);
            fclose(f);
        }
        if (n == sizeof(flash_mem)) {
            loaded = 1;
            pm_log("save.flash.tmp loaded: complete image, newer than save.flash (rename did not happen)");
            pm_flash_mark_all(); /* the join writes it to save.flash */
        } else {
            memset(flash_mem, 0xFF, sizeof(flash_mem));
            f = fopen("save.flash", "rb");
            if (f) {
                n = fread(flash_mem, 1, sizeof(flash_mem), f);
                fclose(f);
                loaded = 1;
                pm_log("save.flash loaded %u bytes", (unsigned)n);
            }
        }
    }
    if (!loaded) {
        pm_flash_mark_all();
        pm_flash_flush("new file");
        pm_log("save.flash new");
    } else if (pm_debug_has("flashselftest")) {
        u32 h = 0, k;
        for (k = 0; k < FLASH_SIZE; k++) h = h * 31u + flash_mem[k];
        pm_log("flash selftest: loaded hash %08x", h);
    }
    if (pm_debug_has("flashselftest")) flash_selftest();
}

/* Test switch flashselftest: one save pattern through the real osFlash calls (erase sector 3, 39 pages, erase sector 0, one
 * page), then flashfake joins at once, like a HOME press during the 70 ms wait. 3ds/tools/flash_selftest.py checks save.flash. */
static void flash_selftest(void) {
    u8 pg[FLASH_PAGE];
    u32 i, p, crc = 0;
    osFlashSectorErase(3 * 128);
    for (p = 0; p < 39; p++) {
        for (i = 0; i < FLASH_PAGE; i++) pg[i] = (u8)(p * 7 + i);
        flash_wr_src = pg;
        osFlashWriteArray(3 * 128 + p);
    }
    osFlashSectorErase(0);
    for (i = 0; i < FLASH_PAGE; i++) pg[i] = (u8)(0xA5 + i);
    flash_wr_src = pg;
    osFlashWriteArray(0);
    for (i = 0; i < FLASH_SIZE; i++) crc = crc * 31u + flash_mem[i];
    pm_log("flash selftest: ram hash %08x", crc);
}

void osFlashReadArray(OSIoMesg* mb, s32 pri, u32 pageNum, void* dramAddr, u32 pageCount, OSMesgQueue* mq) {
    (void)pri;
    flash_init();
    if ((pageNum + pageCount) * FLASH_PAGE <= FLASH_SIZE) memcpy(dramAddr, flash_mem + pageNum * FLASH_PAGE, pageCount * FLASH_PAGE);
    else memset(dramAddr, 0xFF, pageCount * FLASH_PAGE);
    if (mq) osSendMesg(mq, (OSMesg)mb, OS_MESG_NOBLOCK);
}
void osFlashWriteBuffer(OSIoMesg* mb, s32 pri, void* dramAddr, OSMesgQueue* mq) {
    (void)pri;
    flash_wr_src = dramAddr;
    if (mq) osSendMesg(mq, (OSMesg)mb, OS_MESG_NOBLOCK);
}
s32 osFlashWriteArray(u32 pageNum) {
    flash_init();
    if ((pageNum + 1) * FLASH_PAGE > FLASH_SIZE || !flash_wr_src) return -1;
    pm_flash_put(pageNum * FLASH_PAGE, flash_wr_src, FLASH_PAGE);
    return 0;
}
s32 osFlashSectorErase(u32 pageNum) {
    u32 off = pageNum / 128u * FLASH_SECTOR;
    flash_init();
    if (off + FLASH_SECTOR > FLASH_SIZE) return -1;
    pm_flash_fill(off, FLASH_SECTOR);
    return 0;
}
void osInvalDCache(void* addr, s32 nbytes) { (void)addr; (void)nbytes; }
void osWritebackDCache(void* addr, s32 nbytes) { (void)addr; (void)nbytes; }
OSPiHandle* osFlashInit(void) { flash_init(); return NULL; }
