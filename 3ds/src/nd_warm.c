/* COINTEX2: texture warm for the item entity frames (coin spin, coin sparkle). A frame that is bound for the first time uploads its texture on
 * the walker (1 to 3.6 ms a miss; a coin drop after a battle had 34 misses, 6 to 9 ms a step). The first real bind of each frame is recorded here
 * with its exact pm_tex_load arguments (nd_warm_record, called by nd_tex_bind_desc on its load arm). At the next battle end the table is replayed as
 * warm loads, a few a step, in the covered steps (nd_warm_step), so the slots are cached when the coins draw. A warmed slot is pinned
 * (pm_tex_pin_cur) so the LRU eviction keeps it until it is drawn. The record survives scenes; it clears when the world HUD cache buffer is
 * rebuilt (nd_warm_reset, hud_element_clear_cache): the recorded source pointers point into that buffer. Only sources that item_entity_load
 * named (nd_warm_note_src) are recorded. */
#include <string.h>
#include "nd_api.h"
#include "pm_tex.h"
#include "pm_gpu.h"
#include "pm_port.h"

#define WARM_N 64
#define WARM_PIN_FRAMES 1800u
static const void* warm_src[WARM_N]; /* raster data pointers of item entity scripts */
static NdBindDesc warm_rec[WARM_N];
static int warm_src_n, warm_n, warm_pos = -1; /* warm_pos: next record to replay, -1 idle */

void nd_warm_reset(void) { warm_src_n = warm_n = 0; warm_pos = -1; }
int nd_warm_count(void) { return warm_n; }
int nd_warm_pending(void) { return warm_pos >= 0 && warm_pos < warm_n; }
const NdBindDesc* nd_warm_get(int i) { return i >= 0 && i < warm_n ? &warm_rec[i] : NULL; }

void nd_warm_note_src(const void* src) {
    for (int i = 0; i < warm_src_n; i++) if (warm_src[i] == src) return;
    if (warm_src_n < WARM_N) warm_src[warm_src_n++] = src;
}

static int warm_same(const NdBindDesc* a, const NdBindDesc* b) {
    return a->src == b->src && a->pal == b->pal && a->pal_n == b->pal_n && a->fmt == b->fmt && a->siz == b->siz && a->stride == b->stride &&
           a->w == b->w && a->h == b->h && !memcmp(a->wrap, b->wrap, sizeof a->wrap);
}

/* nd_tex_bind_desc load arm: one compare per noted source on a load (not on a bound hit). */
void nd_warm_record(const NdBindDesc* d) {
    int i;
    for (i = 0; i < warm_src_n; i++) if (warm_src[i] == d->src) break;
    if (i == warm_src_n) return;
    for (i = 0; i < warm_n; i++) if (warm_same(&warm_rec[i], d)) return;
    if (warm_n < WARM_N) warm_rec[warm_n++] = *d;
}

/* The load of nd_tex_bind_desc, with the same arguments and the same order: wrap, load. Then the slot is pinned. The flush is done once
 * by warm_run for the whole slice (COINTEX2b): one flush per record cost a batch close each, and no draw is submitted inside the slice. */
static void warm_one(const NdBindDesc* d) {
    pm_tex_set_wrap(d->wrap[0], d->wrap[1], d->wrap[2], d->wrap[3]);
    pm_tex_load(d->src, d->fmt, d->siz, d->w, d->h, d->pal, d->pal_n, d->stride);
    pm_tex_pin_cur(WARM_PIN_FRAMES);
}

typedef struct { int from, n; } WarmArg;
static void warm_run(void* a) { /* walker side (a reader entry: the texture source is game RAM) */
    const WarmArg* w = (const WarmArg*)a;
    int end = w->from + w->n < warm_n ? w->from + w->n : warm_n;
    if (w->from >= end) return;
    pm_gpu_flush(); /* the flush of the first record, for the whole slice */
    for (int i = w->from; i < end; i++) warm_one(&warm_rec[i]);
}
/* Test hook and walker body in one: replay records from..from+n-1. */
void nd_warm_replay(int from, int n) { WarmArg w = { from, n }; warm_run(&w); }

void nd_warm_begin(void) { warm_pos = warm_n ? 0 : -1; } /* battle end: start a pass */
/* Logic thread, once a step: replay up to per records (a step stays near 5 ms). */
void nd_warm_step(int per) {
    if (!nd_warm_pending()) return;
    WarmArg w = { warm_pos, per };
    if (w.from + w.n > warm_n) w.n = warm_n - w.from;
    warm_pos += w.n;
    if (warm_pos >= warm_n) warm_pos = -1;
    pm_wq_post_reader(warm_run, &w, sizeof w);
}
