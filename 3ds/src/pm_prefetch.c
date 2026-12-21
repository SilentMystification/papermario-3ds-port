/* MAPX-4: the map prefetch. A map change knows its target at CHANGE_MAP_INIT (set_game_mode(GAME_MODE_CHANGE_MAP), pm_map.c), about 15 steps
 * before the load. A core-1 thread (lowest priority, below the audio threads) fills side buffers (two for a map; three for a battle: shape, hit, bg) allocated from the heap when the job is
 * posted (skipped when the allocation fails): slot 0 reads romfs:/shape/<map>_shape.nds (MAPROMFS: no Yay0 decode of a shape), slot 1 Yay0-decodes
 * <map>_hit from the asset bytes in the RAM ROM image. decode_yay0 (pm_map.c) takes a buffer whose source bytes and size match (and, for the shape,
 * the name): it waits for the job (it is done long before the load), copies the bytes and does the fix-ups and invalidation as before. The bytes are
 * the same as the game-thread load or decode of the same source, so the result is the same; a job that failed or never ran leaves decode_yay0 to load or decode on the game thread.
 * A taken or failed buffer is freed by decode_yay0's take; a buffer never taken is freed at the next post.
 * The game thread touches a slot only after the job has ended (pf_wait), the worker only between post and its end signal.
 * BTLWIPE F4: the same thread pre-decodes the samples of the battle song (pm_prefetch_song, posted by bgm_push_battle_song at the start of the
 * star wipe) into the DSP sample cache (pm_dspa_predecode), so the voice starts of the new song about 11 steps later find their samples and
 * the render thread does not decode on core 1 while the wipe runs. A posted map job runs first, between two samples. */
#include <3ds.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include "pm_port.h"
#include "pm_setup.h"
#include "pm_thread.h"
#include "pm_dspaud.h"
#include "pm_resident.h"

int pm_yay0_raw(const unsigned char* src, unsigned src_len, unsigned char* dst, unsigned dst_len); /* pm_map.c */
int pm_shape_load_nds(unsigned char* buf, unsigned size, const char* name); /* pm_map.c */
void pm_log_prof_line(const char* fmt, ...);

#define PF_N 3
/* BUDGET3: the side buffer of a slot is allowed when it fits the runtime budget (heap free minus the reserve floor), not a fixed cap.
 * Shape, hit and bg (BTLPF) use the same test; a slot that does not fit is decoded on the game thread as before. */
unsigned pm_reserve_floor_bytes(void);
unsigned pm_heap_free_kb(void); /* pm_mem.c */
static int pf_fits(unsigned need) {
    PrBudget b;
    b.heap_free = pm_heap_free_kb() << 10;
    b.reserve_floor = pm_reserve_floor_bytes();
    return need <= pr_budget_bytes(&b);
}
static unsigned char* pf_buf[PF_N]; /* heap, game thread only: set in post, freed in take or the next post */
typedef struct { char name[24]; const unsigned char* src; unsigned clen, dec; volatile int st; } PfSlot; /* st: 0 empty, 1 posted, 2 ready, 3 failed */
static PfSlot pf[PF_N];
static Thread pf_th;
static LightEvent pf_go, pf_done;
static volatile int pf_busy; /* a posted job not yet ended */
static volatile int pf_claim; /* BTLPF: 1 once a thread (core 1 or the game thread) starts the posted job; the other one does not run it */
static volatile int pf_song = -1; /* BTLWIPE F4: a posted song pre-decode (song id), -1 none */
int au_song_samples(int songID, DspaSample* out, int max); /* dsp_voice.c */
void pm_dspa_predecode(const DspaSample* list, int n); /* pm_dspaud.c */
#define PF_SMP 64
static DspaSample pf_smp[PF_SMP]; /* worker only */

static void pf_run_slots(void) { /* the posted slots, run by the one thread that claimed the job */
    for (int i = 0; i < PF_N; i++) {
        PfSlot* s = &pf[i];
        if (s->st != 1) continue;
        s->st = (i == 0 ? pm_shape_load_nds(pf_buf[i], s->dec, s->name) : pm_yay0_raw(s->src, 0x100000u, pf_buf[i], s->dec)) ? 2 : 3; /* MAPROMFS: slot 0 reads the .nds file */
    }
    __atomic_store_n(&pf_busy, 0, __ATOMIC_RELEASE);
    LightEvent_Signal(&pf_done);
}
/* the posted map job, if any (pf_busy is set after its slots, cleared after they ran). BTLPF: the claim makes the job run once, on core 1 or
 * on the game thread (pf_wait), so a job that core 1 has not started (lowest priority, starved) does not hold the game thread. */
static void pf_maps(void) {
    if (!__atomic_load_n(&pf_busy, __ATOMIC_ACQUIRE)) return;
    if (__atomic_exchange_n(&pf_claim, 1, __ATOMIC_ACQ_REL)) return;
    pf_run_slots();
}
#define PFF_N 3 /* MTX2: the .nds header (16 B), the .seam, the .dlc of one shape */
static char pff_path[PFF_N][96]; static unsigned char* pff_buf[PFF_N]; static unsigned pff_len[PFF_N]; static volatile int pff_busy; static LightEvent pff_done; /* MTX2 */
static void pff_run(void) { if (!__atomic_load_n(&pff_busy, __ATOMIC_ACQUIRE)) return; /* worker: MTX2 */
    for (int i = 0; i < PFF_N; i++) { FILE* f = fopen(pff_path[i], "rb"); long n = -1; if (f && fseek(f, 0, SEEK_END) == 0) n = ftell(f); if (i == 0 && n > 16) n = 16;
        if (f && n > 0 && fseek(f, 0, SEEK_SET) == 0 && (pff_buf[i] = malloc((size_t)n)) && fread(pff_buf[i], 1, (size_t)n, f) == (size_t)n) pff_len[i] = (unsigned)n;
        else { free(pff_buf[i]); pff_buf[i] = NULL; pff_len[i] = 0; } if (f) fclose(f); }
    __atomic_store_n(&pff_busy, 0, __ATOMIC_RELEASE); LightEvent_Signal(&pff_done); }
extern unsigned pm_lag_pf_t; /* LAGLOG: pm_map.c, ticks of the prefetch waits of one map change */
static void pff_wait(void) { if (!__atomic_load_n(&pff_busy, __ATOMIC_ACQUIRE)) return; const unsigned t0 = pm_ticks(); while (__atomic_load_n(&pff_busy, __ATOMIC_ACQUIRE)) { LightEvent_WaitTimeout(&pff_done, 16000000LL); pm_audio_pump(); /* AUHITCH */ } pm_lag_pf_t += pm_ticks() - t0; }
void pm_prefetch_files_release(void) { pff_wait(); for (int i = 0; i < PFF_N; i++) { free(pff_buf[i]); pff_buf[i] = NULL; pff_len[i] = 0; pff_path[i][0] = 0; } }
static int pf_start(void); void pm_prefetch_files(const char* shape) { static const char* const ext[PFF_N] = { "nds", "seam", "dlc" }; pm_prefetch_files_release(); if (!pf_start()) return;
    for (int i = 0; i < PFF_N; i++) snprintf(pff_path[i], sizeof pff_path[i], "%s/%s.%s", pm_shape_dir, shape, ext[i]);
    LightEvent_Clear(&pff_done); __atomic_store_n(&pff_busy, 1, __ATOMIC_RELEASE); LightEvent_Signal(&pf_go); }
FILE* pm_pf_fopen(const char* path, const char* mode) { /* a posted path from memory (waits for the job), else the file */
    for (int i = 0; i < PFF_N; i++) if (pff_path[i][0] && strcmp(path, pff_path[i]) == 0) { pff_wait(); if (pff_buf[i]) { pm_xf.pff_n++; return fmemopen(pff_buf[i], pff_len[i], mode); } break; }
    return fopen(path, mode); }
static void bs_maps(void); /* BTLSTG: the battle staging job (below) */
/* BUDGET6: neighbour hits for the map cache (pm_mapcache.c). The game thread posts up to PM_NB_N ROM sources of the exits of the
 * map it loaded; this thread decodes them (pm_yay0_raw, the same bytes as the game's yay0_decode) into heap buffers; the game thread
 * takes them at the next map load (pm_prefetch_nb_wait) and keeps them in the store, only when the store has room.
 * Shared state: the game thread writes a slot only before the post and after the wait; the worker writes only its slot results. */
#define PM_NB_N 16
typedef struct { unsigned node; unsigned key; const unsigned char* src; unsigned dec; unsigned char* buf; int st; } PmNbSlot; /* st: 0 empty, 1 posted, 2 ready, 3 failed */
static PmNbSlot nb_slot[PM_NB_N];
static int nb_n;
static volatile int nb_busy, nb_claim;
static LightEvent nb_done;
static void nb_run(void) {
    for (int i = 0; i < nb_n; i++) {
        PmNbSlot* s = &nb_slot[i];
        if (s->st != 1) continue;
        s->buf = malloc(s->dec);
        s->st = (s->buf && pm_yay0_raw(s->src, 0x100000u, s->buf, s->dec)) ? 2 : 3;
        if (s->st == 3) { free(s->buf); s->buf = NULL; }
    }
    __atomic_store_n(&nb_busy, 0, __ATOMIC_RELEASE);
    LightEvent_Signal(&nb_done);
}
static void nb_maps(void) { /* the prefetch thread's share: claims the posted job once */
    if (!__atomic_load_n(&nb_busy, __ATOMIC_ACQUIRE)) return;
    if (__atomic_exchange_n(&nb_claim, 1, __ATOMIC_ACQ_REL)) return;
    nb_run();
}
/* game thread: post n ROM sources (src[i], decoded size dec[i]); a job still pending is waited for first */
void pm_prefetch_nb_wait(void);
void pm_prefetch_nb_post(int n, const unsigned* node, const unsigned* key, const unsigned char* const* src, const unsigned* dec) {
    pm_prefetch_nb_wait();
    if (n <= 0 || !pf_start()) return;
    if (n > PM_NB_N) n = PM_NB_N;
    for (int i = 0; i < n; i++) {
        nb_slot[i].node = node[i];
        nb_slot[i].key = key[i];
        nb_slot[i].src = src[i];
        nb_slot[i].dec = dec[i];
        nb_slot[i].buf = NULL;
        nb_slot[i].st = (src[i] && dec[i]) ? 1 : 0;
    }
    nb_n = n;
    LightEvent_Clear(&nb_done);
    __atomic_store_n(&nb_claim, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&nb_busy, 1, __ATOMIC_RELEASE);
    LightEvent_Signal(&pf_go);
}
/* game thread: waits for the posted job (a job no thread has claimed runs here, as pf_wait) */
void pm_prefetch_nb_wait(void) {
    while (__atomic_load_n(&nb_busy, __ATOMIC_ACQUIRE)) {
        if (!__atomic_exchange_n(&nb_claim, 1, __ATOMIC_ACQ_REL)) { nb_run(); break; }
        LightEvent_WaitTimeout(&nb_done, 16000000LL); pm_audio_pump();
    }
}
/* game thread, after the wait: the slots of the last job (st 2 ready with buf, st 3 failed); the caller frees each buf it takes */
int pm_prefetch_nb_count(void) { return nb_n; }
unsigned char* pm_prefetch_nb_take(int i, unsigned* node, unsigned* key, const unsigned char** src, unsigned* dec, int* ok) {
    PmNbSlot* s = &nb_slot[i];
    unsigned char* b = s->buf;
    *node = s->node; *key = s->key; *src = s->src; *dec = s->dec; *ok = s->st == 2;
    s->buf = NULL;
    return b;
}

void pm_rom_pin_set(const unsigned (*r)[2], unsigned n); /* pm_os.c */
static unsigned pf_pin[PF_SMP][2]; /* STREAM5: the song's sample ranges for the pin */
static void pf_main(void* arg) {
    (void)arg;
    for (;;) {
        LightEvent_Wait(&pf_go);
        pf_maps();
        bs_maps();
        nb_maps(); /* BUDGET6 */
        pff_run(); /* MTX2 */
        int song = __atomic_exchange_n(&pf_song, -1, __ATOMIC_ACQ_REL);
        if (song < 0) continue;
        int n = au_song_samples(song, pf_smp, PF_SMP);
        /* STREAM5: the sample ranges of the song now playing are pinned in the ROM cache (a song change unpins the last set) */
        for (int k = 0; k < n && k < PF_SMP; k++) { pf_pin[k][0] = (unsigned)(uintptr_t)pf_smp[k].key; pf_pin[k][1] = pf_smp[k].bytes; }
        pm_rom_pin_set(pf_pin, (unsigned)(n < PF_SMP ? n : PF_SMP));
        for (int k = 0; k < n; k++) {
            pf_maps();
            bs_maps();
            pm_dspa_predecode(&pf_smp[k], 1);
        }
    }
}
/* SONGSCAN: the sample list of one song, one warn line per sample (ROM offset, bytes). Debug songscan only (pm_dbg_game.c): the log is parsed by
 * 3ds/tools/song_samples_from_log.py. */
void pm_song_samples_log(int song) {
    static DspaSample buf[PF_SMP];
    int n = au_song_samples(song, buf, PF_SMP);
    pm_log_w("songsamp: song %d samples %d", song, n);
    for (int k = 0; k < n; k++) pm_log_w("songsamp: song %d off %08x bytes %u", song, (unsigned)(uintptr_t)buf[k].key, (unsigned)buf[k].bytes);
}
static LightEvent bs_done;
static int pf_start(void) { /* 0 when the thread cannot run (the caller does the work itself) */
    if (!pf_th) {
        LightEvent_Init(&pf_go, RESET_ONESHOT);
        LightEvent_Init(&pf_done, RESET_STICKY);
        LightEvent_Init(&pff_done, RESET_STICKY); /* MTX2 */
        LightEvent_Init(&bs_done, RESET_STICKY); /* BTLSTG */
        LightEvent_Init(&nb_done, RESET_STICKY); /* BUDGET6 */
        pf_th = pm_thread_create(pf_main, NULL, 16 * 1024, 0x3F, 1, "prefetch"); /* MAPROMFS: stdio and FS calls on this thread now */
        if (!pf_th) { pf_th = (Thread)1; pm_log_w("prefetch: no core-1 thread, the game thread decodes"); }
    }
    return pf_th != (Thread)1;
}
/* Logic thread, bgm_push_battle_song: pre-decode the samples of songID. A song still pending is replaced. */
void pm_prefetch_song(int songID) {
    if (songID < 0 || !pm_dspa_enabled || !pf_start()) return;
    __atomic_store_n(&pf_song, songID, __ATOMIC_RELEASE);
    LightEvent_Signal(&pf_go);
}
/* BTLPF: a posted job that no thread has claimed yet runs here, on the game thread, instead of waiting for core 1 (a starved core-1 job
 * made the game thread spin in the 16 ms wait). A job core 1 claimed is waited for as before. */
static void pf_wait(void) {
    while (__atomic_load_n(&pf_busy, __ATOMIC_ACQUIRE)) {
        if (!__atomic_exchange_n(&pf_claim, 1, __ATOMIC_ACQ_REL)) { pf_run_slots(); break; }
        LightEvent_WaitTimeout(&pf_done, 16000000LL); pm_audio_pump(); /* AUHITCH */
    }
}
static void pf_release(int i) {
    free(pf_buf[i]);
    pf_buf[i] = NULL;
    pf[i].st = 0;
}
/* Game thread, at the start of a map change: names and sources of the two assets (src: their bytes in the ROM image, NULL when not resident). */
void pm_prefetch_post(const char* shape, const unsigned char* ssrc, unsigned scl, unsigned sdec, const char* hit, const unsigned char* hsrc, unsigned hcl, unsigned hdec, const char* bg, const unsigned char* bsrc, unsigned bcl, unsigned bdec) {
    pf_wait();
    for (int i = 0; i < PF_N; i++) pf_release(i);
    if (!pf_start()) return;
    const char* nm[PF_N] = { shape, hit, bg };
    const unsigned char* sr[PF_N] = { ssrc, hsrc, bsrc };
    const unsigned dc[PF_N] = { sdec, hdec, bdec }, cl[PF_N] = { scl, hcl, bcl };
    int any = 0;
    for (int i = 0; i < PF_N; i++) {
        PfSlot* s = &pf[i];
        if (!sr[i] || !dc[i] || !pf_fits(dc[i])) continue;
        pf_buf[i] = memalign(16, dc[i]);
        if (!pf_buf[i]) { pm_log_w("prefetch: no heap for %s, the game thread decodes it", nm[i]); continue; }
        snprintf(s->name, sizeof s->name, "%s", nm[i]);
        s->src = sr[i]; s->clen = cl[i]; s->dec = dc[i]; s->st = 1; any = 1;
    }
    if (!any) return;
    LightEvent_Clear(&pf_done);
    __atomic_store_n(&pf_claim, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&pf_busy, 1, __ATOMIC_RELEASE);
    LightEvent_Signal(&pf_go);
}
/* Game thread, in decode_yay0: 1 when a slot loaded the same source (size and the compressed bytes equal: the shape load in world.c calls
 * load_asset_by_name inside its own file, so no asset name reaches decode_yay0 for it) and its dec bytes were copied to dst. nds: the shape
 * name for a shape load (slot 0 holds the .nds bytes of that name only), NULL otherwise (slot 1 only). */
int pm_prefetch_take(const void* src, void* dst, unsigned dec, const char* nds) {
    if (!pf_th || pf_th == (Thread)1) return 0;
    for (int i = 0; i < PF_N; i++) {
        PfSlot* s = &pf[i];
        if ((i == 0) != (nds != NULL) || (nds && strcmp(s->name, nds) != 0)) continue; /* MAPROMFS: slot 0 holds .nds bytes, only a shape takes it */
        if (s->st == 0 || s->dec != dec || memcmp(src, s->src, s->clen) != 0) continue;
        pf_wait();
        int ok = s->st == 2;
        if (ok) memcpy(dst, pf_buf[i], dec);
        pf_release(i);
        return ok;
    }
    return 0;
}

/* BTLSTG: the battle's staged assets. A slot holds the raw bytes of the battle area section (kind 0, dma_copy of battle.c load_battle_section)
 * or the decoded bytes of one formation sprite (kind 1, spr_load_sprite: the ROM read and the Yay0 decode). Core 1 fills them with the claim
 * scheme of the map job (bs_claim: one thread runs the job; the game thread runs it only in bs_wait, when core 1 has not started it). The
 * loader takes a ready slot (pm_bs_*), copies it, and frees it; a missing slot leaves the loader to read ROM itself. Staged bytes are heap:
 * the total is capped (BS_TOTAL), and a slot whose memalign fails waits in st 4 for pm_bs_retry at PRE_BATTLE_LOAD. */
void nuPiReadRom(u32 rom_addr, void* buf, u32 size); /* pm_os.c */
unsigned pm_walk_stamp(void); void pm_walk_read(const char* why, unsigned s); /* nd_wq.c, nd_walk.c */
#define BS_N 8
#define BS_TOTAL 0x60000u
typedef struct { unsigned key; unsigned src, clen, dec; unsigned char* buf; int kind; volatile int st; } BsSlot; /* st: 0 empty, 1 posted, 2 ready, 3 failed, 4 no memory yet */
static BsSlot bs[BS_N];
static unsigned bs_total; /* game thread only: bytes of the allocated slots */
static volatile int bs_busy, bs_claim;
static void bs_run(void) { /* the posted slots, one thread at a time */
    for (int i = 0; i < BS_N; i++) {
        BsSlot* s = &bs[i];
        if (s->st != 1) continue;
        if (s->kind == 0) { nuPiReadRom(s->src, s->buf, s->dec); s->st = 2; }
        else { unsigned char* tmp = malloc(s->clen); int ok = 0;
            if (tmp) { nuPiReadRom(s->src, tmp, s->clen); ok = pm_yay0_raw(tmp, s->clen, s->buf, s->dec); free(tmp); }
            s->st = ok ? 2 : 3; }
    }
    __atomic_store_n(&bs_busy, 0, __ATOMIC_RELEASE);
    LightEvent_Signal(&bs_done);
}
static void bs_maps(void) { /* core 1: the posted battle job, once */
    if (!__atomic_load_n(&bs_busy, __ATOMIC_ACQUIRE)) return;
    if (__atomic_exchange_n(&bs_claim, 1, __ATOMIC_ACQ_REL)) return;
    bs_run();
}
static void bs_wait(void) { /* game thread: a job core 1 has not claimed runs here; a claimed one is waited for */
    while (__atomic_load_n(&bs_busy, __ATOMIC_ACQUIRE)) {
        if (!__atomic_exchange_n(&bs_claim, 1, __ATOMIC_ACQ_REL)) { bs_run(); break; }
        LightEvent_WaitTimeout(&bs_done, 16000000LL); pm_audio_pump(); /* AUHITCH */
    }
}
static void bs_free(BsSlot* s) {
    if (s->buf) bs_total -= s->dec;
    free(s->buf);
    s->buf = NULL;
    s->st = 0;
}
static int bs_alloc(BsSlot* s) { /* 1: the slot is posted (st 1); 0: no memory or over BS_TOTAL, st stays 4 */
    if (bs_total + s->dec > BS_TOTAL) return 0;
    s->buf = memalign(16, s->dec);
    if (!s->buf) return 0;
    bs_total += s->dec;
    s->st = 1;
    return 1;
}
/* Game thread, encounter start: free the previous battle's slots (after its job). */
void pm_bs_begin(void) {
    if (!pf_th || pf_th == (Thread)1) return;
    bs_wait();
    for (int i = 0; i < BS_N; i++) bs_free(&bs[i]);
    bs_total = 0;
}
/* Game thread: plan one asset (kind 0 area bytes at ROM src; kind 1 sprite compressed at src, clen bytes, decodes to dec bytes). */
void pm_bs_add(int kind, unsigned key, unsigned src, unsigned clen, unsigned dec) {
    if (!pf_th || pf_th == (Thread)1 || !dec || dec > 0x40000u) return;
    for (int i = 0; i < BS_N; i++) if (bs[i].st && bs[i].kind == kind && bs[i].key == key) return;
    for (int i = 0; i < BS_N; i++) {
        BsSlot* s = &bs[i];
        if (s->st) continue;
        s->kind = kind; s->key = key; s->src = src; s->clen = clen; s->dec = dec; s->st = 4;
        bs_alloc(s);
        return;
    }
}
/* Game thread: post the slots allocated so far (the job runs on core 1; the game thread only claims it in bs_wait). */
void pm_bs_submit(void) {
    int any = 0;
    if (!pf_th || pf_th == (Thread)1 || __atomic_load_n(&bs_busy, __ATOMIC_ACQUIRE)) return;
    for (int i = 0; i < BS_N; i++) if (bs[i].st == 1) any = 1;
    if (!any) return;
    LightEvent_Clear(&bs_done);
    __atomic_store_n(&bs_claim, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&bs_busy, 1, __ATOMIC_RELEASE);
    LightEvent_Signal(&pf_go);
}
/* Game thread, PRE_BATTLE_LOAD (the wipe is closed): one more try for the slots that had no memory. Never waits for the job: a job still
 * running is left alone (the loader reads ROM itself for a slot that is not ready). */
void pm_bs_retry(void) {
    if (!pf_th || pf_th == (Thread)1 || __atomic_load_n(&bs_busy, __ATOMIC_ACQUIRE)) return;
    for (int i = 0; i < BS_N; i++) if (bs[i].st == 4) bs_alloc(&bs[i]);
    pm_bs_submit();
}
/* Loader, spr_load_sprite (101b90_len_8f0.c): claim the ready sprite slot idx. Returns its decoded bytes (the loader owns them and frees them)
 * and sets *dec; NULL when none. The walker drain of the copy runs here (the loader writes heap RAM a queued walk may read). */
unsigned char* pm_bs_sprite_claim(s32 idx, unsigned* dec) {
    if (!pf_th || pf_th == (Thread)1) return NULL;
    bs_wait();
    for (int i = 0; i < BS_N; i++) {
        BsSlot* s = &bs[i];
        if (s->st != 2 || s->kind != 1 || s->key != (unsigned)idx) continue;
        pm_walk_read("btlstg", pm_walk_stamp());
        unsigned char* buf = s->buf;
        *dec = s->dec;
        bs_total -= s->dec;
        s->buf = NULL;
        s->st = 0;
        return buf;
    }
    return NULL;
}
/* Loader, load_battle_section (battle.c): copy a ready area slot (ROM start, len) to dst and free it. 1 when copied. */
int pm_bs_area_take(unsigned start, unsigned len, void* dst) {
    if (!pf_th || pf_th == (Thread)1) return 0;
    bs_wait();
    for (int i = 0; i < BS_N; i++) {
        BsSlot* s = &bs[i];
        if (s->st != 2 || s->kind != 0 || s->key != start || s->dec != len) continue;
        pm_walk_read("btlstg", pm_walk_stamp());
        memcpy(dst, s->buf, len);
        bs_free(s);
        return 1;
    }
    return 0;
}
