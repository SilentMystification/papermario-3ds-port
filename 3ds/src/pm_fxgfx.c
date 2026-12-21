/* QTMBUF: one aligned RAM copy of the effect graphics per effect index. A hammer hit reloads dust graphics every time; the ROM read
 * waited for the walker and invalidated textures. A copy that is still cached makes no ROM read, no wait and no invalidate. */
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include "pm_fxgfx.h"

extern unsigned pm_frame_n; /* pm_main.c: the logic step counter */
extern const unsigned char* pm_rom_ptr(unsigned addr, unsigned len);
extern int pm_rom_plain(unsigned a, unsigned n); /* pm_os.c */
extern void pm_walk_read(const char* why, unsigned s);
extern unsigned pm_walk_stamp(void);
extern void pm_tex_invalidate(const void* ptr, unsigned size);

#define FXG_N 256u /* effect indices; an index outside this range keeps the old load */
/* BUDGET5: bytes of all copies. 128 KB until pm_fxgfx_set_budget (pm_main.c, after the ROM): then 1/16 of the heap free above the reserve floor, never below 128 KB. */
#include "pm_cachecap.h"
static unsigned fxg_cap = PM_FXG_CAP_OLD;
void pm_fxgfx_set_budget(unsigned heap_free, unsigned floor) { fxg_cap = pm_cap_share(heap_free, floor, PM_CAP_SHIFT_SHARE, PM_FXG_CAP_OLD); }

typedef struct {
    void* p;
    unsigned rom, len;
    int busy;
    unsigned idle_step;
} FxgEntry;

static FxgEntry fxg[FXG_N];
static unsigned fxg_bytes;

static void fxg_drop(FxgEntry* e) {
    pm_tex_invalidate(e->p, e->len);
    free(e->p);
    fxg_bytes -= e->len;
    memset(e, 0, sizeof *e);
}

void* pm_fxgfx_get(int idx, unsigned a, unsigned b) {
    if ((unsigned)idx >= FXG_N || b <= a) return NULL;
    unsigned n = b - a;
    FxgEntry* e = &fxg[idx];
    if (e->p != NULL) {
        if (e->rom == a && e->len == n) {
            e->busy = 1;
            return e->p;
        }
        if (e->busy) return NULL;
        fxg_drop(e);
    }
    if (n > fxg_cap || !pm_rom_plain(a, n)) return NULL;
    const unsigned char* src = pm_rom_ptr(a, n);
    if (src == NULL) return NULL;
    /* Evict idle copies, oldest first, until the new one fits. An idle copy of age < 2 steps stays. */
    while (fxg_bytes + n > fxg_cap) {
        int best = -1;
        for (unsigned i = 0; i < FXG_N; i++) {
            FxgEntry* o = &fxg[i];
            if (o->p == NULL || o->busy || o->idle_step + 2u > pm_frame_n) continue;
            if (best < 0 || o->idle_step < fxg[best].idle_step) best = (int)i;
        }
        if (best < 0) return NULL;
        fxg_drop(&fxg[best]);
    }
    void* p = memalign(16, n);
    if (p == NULL) return NULL;
    pm_walk_read("fxgfx", pm_walk_stamp()); /* the copy writes RAM that the last walk may have read */
    memcpy(p, src, n);
    pm_tex_invalidate(p, n);
    e->p = p;
    e->rom = a;
    e->len = n;
    e->busy = 1;
    e->idle_step = 0;
    fxg_bytes += n;
    return p;
}

int pm_fxgfx_put(const void* g) {
    if (g == NULL) return 0;
    for (unsigned i = 0; i < FXG_N; i++) {
        if (fxg[i].p == g) {
            fxg[i].busy = 0;
            fxg[i].idle_step = pm_frame_n;
            return 1;
        }
    }
    return 0;
}

void pm_fxgfx_idle_all(void) {
    for (unsigned i = 0; i < FXG_N; i++) {
        if (fxg[i].p != NULL) {
            fxg[i].busy = 0;
            fxg[i].idle_step = pm_frame_n;
        }
    }
}
