/* romseg_test.c: host unit for STREAM3 (pm_romseg.c, pm_romcache.c). Prints "romseg ok" or the failing checks.
 * Inputs: the keep table (3ds/src/rom_remap.h), the hot ranges (3ds/src/rom_hot.h, generated from the ROM by
 * 3ds/tools/rom_hot_join.py) and a synthetic ROM image of PM_ROM_FULL bytes (the bytes are a function of the address).
 * Checks, for three budgets (N3DS, 64 MB, 48 MB) and a too-small one:
 *   every hot range is resident and equals the file; the block holds no more than the allocation;
 *   a random walk over the keep ranges: resident reads come from the block, streamed reads come from the block cache,
 *   every read equals the file, and the file is never read (by the cache) inside a hot range.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rom_remap.h"
#include "rom_hot.h"
#include "pm_romseg.h"
#include "pm_romcache.h"

static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define KB(x) ((uint32_t)(x) * 1024u)
#define HEAP_O3DS48_KB 12936u
#define HEAP_O3DS64_KB 29320u
#define HEAP_N3DS_KB   90760u
#define LEAVE_KB 3458u
#define CACHE_KB 2048u       /* the cache at the 32 KB piece: 64 slots */
#define SLOT (32u * 1024u)
#define NSLOT 8u

static uint8_t* file;        /* the synthetic ROM image */
static uint32_t rng = 7u;
static uint32_t rnd(void) { rng = rng * 1664525u + 1013904223u; return rng >> 8; }

typedef struct {
    const RomSeg* segs;
    unsigned n;
    const uint8_t* block;
    uint32_t sd_reads, sd_bytes, sd_hot_hits;
    uint32_t hot_start[PM_ROM_HOT_N], hot_len[PM_ROM_HOT_N];
} Walk;

static int hot_overlap(const Walk* w, uint32_t a, uint32_t n) {
    unsigned h;
    for (h = 0; h < PM_ROM_HOT_N; h++)
        if (a < w->hot_start[h] + w->hot_len[h] && a + n > w->hot_start[h]) return 1;
    return 0;
}

/* the SD read of the cache fill: the file bytes, counted; a read that touches a hot range is a violation */
static int sd_file(void* ctx, uint32_t addr, uint8_t* out, uint32_t n) {
    Walk* w = (Walk*)ctx;
    w->sd_reads++;
    w->sd_bytes += n;
    if (hot_overlap(w, addr, n)) w->sd_hot_hits++;
    memcpy(out, file + addr, n);
    return (int)n;
}

static uint32_t keep_total(void) {
    uint32_t t = 0;
    unsigned k;
    for (k = 0; k < sizeof(pm_rom_keep) / sizeof(pm_rom_keep[0]); k++) t += pm_rom_keep[k].len;
    return t;
}

static uint32_t hot_total(void) {
    uint32_t t = 0;
    unsigned h;
    for (h = 0; h < PM_ROM_HOT_N; h++) t += pm_rom_hot[h][1];
    return t;
}

static RomSeg* keep_segs(void) {
    unsigned k, nk = sizeof(pm_rom_keep) / sizeof(pm_rom_keep[0]);
    RomSeg* s = malloc(nk * sizeof(RomSeg));
    for (k = 0; k < nk; k++) { s[k].start = pm_rom_keep[k].start; s[k].len = pm_rom_keep[k].len; s[k].off = pm_rom_keep[k].packed_off; }
    return s;
}

/* the cache fill: a slot fill is rs_read_mixed (resident bytes from the block, the rest from the file) */
static Walk* g_walk;
static int g_segn;
static const RomSeg* g_segs;
static uint8_t* g_block;
static int cache_fill(void* ctx, uint32_t addr, uint8_t* out, uint32_t n) {
    (void)ctx;
    return rs_read_mixed(g_segs, (unsigned)g_segn, g_block, addr, out, n, sd_file, g_walk) == 0 ? (int)n : -1;
}

static void test_budget(const char* label, uint32_t alloc_kb_or_bytes, int bytes_units, uint32_t walk_steps) {
    uint32_t alloc = bytes_units ? alloc_kb_or_bytes : KB(alloc_kb_or_bytes);
    unsigned nk = sizeof(pm_rom_keep) / sizeof(pm_rom_keep[0]);
    RomSeg* keep = keep_segs();
    RomSeg* segs = malloc(4096u * sizeof(RomSeg));
    uint32_t used = 0, hot_used = 0, loaded = 0;
    int n, h;
    uint8_t* block = malloc(alloc ? alloc : 1u);
    uint8_t* slots = malloc(NSLOT * SLOT);
    RomCache c;
    Walk w;
    unsigned i;
    n = rs_build(segs, rs_cap(nk, PM_ROM_HOT_N), keep, nk, pm_rom_hot, PM_ROM_HOT_N, alloc, &used, &hot_used);
    if (n < 0) {
        CHECK(hot_total() > alloc, "%s: build failed but the hot set (%u) fits the allocation (%u)", label, (unsigned)hot_total(), (unsigned)alloc);
        printf("romseg %s: hot set %u KB does not fit the allocation %u KB: PR_ERR_HOT (build refused)\n", label,
               (unsigned)(hot_total() >> 10), (unsigned)(alloc >> 10));
        free(keep); free(segs); free(block); free(slots);
        return;
    }
    CHECK(used <= alloc, "%s: used %u > alloc %u", label, (unsigned)used, (unsigned)alloc);
    CHECK(hot_used == hot_total(), "%s: hot used %u, hot total %u", label, (unsigned)hot_used, (unsigned)hot_total());
    /* segments sorted, not overlapping, block offsets inside the block */
    for (i = 0; i < (unsigned)n; i++) {
        CHECK(segs[i].off + segs[i].len <= used, "%s: segment %u past the used block", label, i);
        if (i > 0) CHECK(segs[i - 1].start + segs[i - 1].len <= segs[i].start, "%s: segment %u overlaps", label, i);
    }
    /* loader: every resident segment copied once from the file (the block bytes are the file bytes) */
    for (i = 0; i < (unsigned)n; i++) { memcpy(block + segs[i].off, file + segs[i].start, segs[i].len); loaded += segs[i].len; }
    CHECK(loaded == used, "%s: loaded %u, used %u", label, (unsigned)loaded, (unsigned)used);
    /* every hot range is one resident segment, equal to the file */
    for (h = 0; h < (int)PM_ROM_HOT_N; h++) {
        uint32_t s = pm_rom_hot[h][0], l = pm_rom_hot[h][1];
        int a = rs_find(segs, (unsigned)n, s), b = rs_find(segs, (unsigned)n, s + l - 1u);
        CHECK(a >= 0 && a == b && segs[a].len >= l, "%s: hot range %08x not resident", label, (unsigned)s);
        if (a >= 0) CHECK(memcmp(block + segs[a].off + (s - segs[a].start), file + s, l) == 0, "%s: hot range %08x differs from the file", label, (unsigned)s);
    }
    /* random walk: resident reads from the block, streamed reads through the cache (its SD fill is the file) */
    memset(&w, 0, sizeof w);
    w.segs = segs; w.n = (unsigned)n; w.block = block;
    for (h = 0; h < (int)PM_ROM_HOT_N; h++) { w.hot_start[h] = pm_rom_hot[h][0]; w.hot_len[h] = pm_rom_hot[h][1]; }
    g_segs = segs; g_segn = n; g_block = block; g_walk = &w;
    CHECK(rc_init(&c, slots, SLOT, NSLOT, PM_ROM_FULL, cache_fill, &w) == 0, "%s: cache init", label);
    {
        /* the cache reader: resident bytes from the block, the rest from sd_file */
        uint32_t steps, bad = 0, resident_reads = 0, streamed_reads = 0;
        uint8_t buf[4096];
        for (steps = 0; steps < walk_steps; steps++) {
            unsigned k = rnd() % nk;
            uint32_t len = 1u + rnd() % 4096u, a;
            if (pm_rom_keep[k].len == 0) continue;
            a = pm_rom_keep[k].start + rnd() % pm_rom_keep[k].len;
            if (a + len > pm_rom_keep[k].start + pm_rom_keep[k].len) len = pm_rom_keep[k].start + pm_rom_keep[k].len - a;
            if (rs_find(segs, (unsigned)n, a) >= 0 && (unsigned)rs_find(segs, (unsigned)n, a) < (unsigned)n) {
                int si = rs_find(segs, (unsigned)n, a);
                if (a + len <= segs[si].start + segs[si].len) {
                    memcpy(buf, block + segs[si].off + (a - segs[si].start), len);
                    if (memcmp(buf, file + a, len) != 0) bad++;
                    resident_reads++;
                    continue;
                }
            }
            /* streamed (or straddling): the cache, which fills its slots by rs_read_mixed */
            if (rc_read(&c, a, buf, len) != 0) { bad++; continue; }
            if (memcmp(buf, file + a, len) != 0) bad++;
            streamed_reads++;
        }
        CHECK(bad == 0, "%s: %u walk reads differ from the file", label, (unsigned)bad);
        CHECK(w.sd_hot_hits == 0, "%s: %u SD reads touched a hot range", label, (unsigned)w.sd_hot_hits);
        printf("romseg %s: alloc %u KB, hot %u KB (resident), block used %u KB, streamed %u KB of the keep ranges, %u segments\n", label,
               (unsigned)(alloc >> 10), (unsigned)(hot_used >> 10), (unsigned)(used >> 10), (unsigned)((keep_total() - used) >> 10), (unsigned)n);
        printf("romseg %s walk: %u resident reads, %u streamed reads, SD reads %u (%u KB), SD reads in hot ranges %u\n", label,
               (unsigned)resident_reads, (unsigned)streamed_reads, (unsigned)w.sd_reads, (unsigned)(w.sd_bytes >> 10), (unsigned)w.sd_hot_hits);
    }
    free(keep); free(segs); free(block); free(slots);
}

static void test_too_small(void) {
    RomSeg* keep = keep_segs();
    RomSeg* segs = malloc(4096u * sizeof(RomSeg));
    uint32_t used = 0, hot_used = 0;
    unsigned nk = sizeof(pm_rom_keep) / sizeof(pm_rom_keep[0]);
    CHECK(rs_build(segs, rs_cap(nk, PM_ROM_HOT_N), keep, nk, pm_rom_hot, PM_ROM_HOT_N, KB(500), &used, &hot_used) == -1, "hot set fits 500 KB (it is %u)", (unsigned)hot_total());
    CHECK(rs_build(segs, 2u, keep, nk, pm_rom_hot, PM_ROM_HOT_N, KB(60000), &used, &hot_used) == -1, "a too small segment array accepted");
    free(keep); free(segs);
    printf("romseg too small: hot %u bytes against 500 KB refused\n", (unsigned)hot_total());
}

int main(void) {
    uint32_t i;
    file = malloc(PM_ROM_FULL);
    for (i = 0; i < PM_ROM_FULL; i++) file[i] = (uint8_t)((i * 2654435761u) >> 24);
    CHECK(keep_total() == PM_ROM_PACKED, "keep total %u, PM_ROM_PACKED %u", (unsigned)keep_total(), (unsigned)PM_ROM_PACKED);
    CHECK(hot_total() == 636172u, "hot total %u (rom_hot_ranges.tsv)", (unsigned)hot_total());
    /* N3DS: the packed image fits (cap is above the image): every keep byte resident */
    test_budget("N3DS", (uint32_t)PM_ROM_PACKED, 1, 20000u);
    /* 64 MB: budget = heap - leave; the block = budget minus the cache */
    test_budget("64MB", HEAP_O3DS64_KB - LEAVE_KB - CACHE_KB, 0, 60000u);
    /* 48 MB: the same */
    test_budget("48MB", HEAP_O3DS48_KB - LEAVE_KB - CACHE_KB, 0, 60000u);
    test_too_small();
    free(file);
    if (fails) { printf("romseg FAILED: %d checks\n", fails); return 1; }
    printf("romseg ok\n");
    return 0;
}
