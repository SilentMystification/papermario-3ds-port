/* pm_romseg.h: the resident segments of the ROM image (STREAM3). Pure C: no game headers, no malloc, no division.
 * A segment maps ROM addresses [start, start+len) to the block at off. The block holds: the hot ROM ranges first (never streamed),
 * then the keep ranges in ROM order (minus the hot bytes) until the allocation is full. The rest of the keep ranges streams
 * (the block cache, pm_romcache.h). Segments are sorted by start and do not overlap. */
#ifndef PM_ROMSEG_H
#define PM_ROMSEG_H

#include <stdint.h>

typedef struct {
    uint32_t start;
    uint32_t len;
    uint32_t off;   /* offset in the block */
} RomSeg;

/* hot: nhot pairs {start, len}, sorted by start, not overlapping. keep: nkeep segments (start, len; off is ignored), sorted.
 * Writes at most cap segments into out, sorted by start. *used = block bytes used, *hot_used = the hot bytes.
 * Returns the segment count, or -1 when the hot set does not fit alloc, the hot ranges are not sorted, or out is too small. */
int rs_build(RomSeg* out, unsigned cap, const RomSeg* keep, unsigned nkeep, const uint32_t (*hot)[2], unsigned nhot,
             uint32_t alloc, uint32_t* used, uint32_t* hot_used);

/* The bound of the segment count (STREAM9). Every keep piece, every hot range, and at most one split per hot range (a hot range inside a
 * keep range cuts that range in two): nkeep + 2 * nhot. The STREAM3 boot used nkeep + nhot + 8, which refused the whole image (68 keep
 * ranges, 73 hot ranges: 208 segments) with a false "hot set" stop. */
unsigned rs_cap(unsigned nkeep, unsigned nhot);

/* The block cache slots for one SD piece (STREAM9, moved from pm_os.c): slots double from 4 while below RS_CACHE_MAX and slots * piece
 * is below RS_CACHE_TARGET. */
#define RS_CACHE_MAX 64u
#define RS_CACHE_TARGET (4u * 1024u * 1024u)
unsigned rs_cache_slots(unsigned piece);

/* The boot plan of the block (STREAM9, pure). rs_block_cap: heap - leave, 0 when leave >= heap. rs_plan: a whole image that fits with its
 * cache is resident (returns need, *streamed 0); else *streamed 1 and the block is cap - cache (0 when cache >= cap). */
unsigned rs_block_cap(unsigned heap, unsigned leave);
unsigned rs_plan(unsigned cap, unsigned need, unsigned cache, int* streamed);

/* Index of the segment that holds addr, or -1. */
int rs_find(const RomSeg* segs, unsigned n, uint32_t addr);

/* Fill out (len bytes) with ROM bytes [addr, addr+len): a resident byte is copied from the block, any other byte is read by sd
 * (sd(ctx, addr, out, n) returns n or -1). A hot byte never reaches sd while its segment is resident. Returns 0 or -1. */
typedef int (*RsSdFn)(void* ctx, uint32_t addr, uint8_t* out, uint32_t n);
int rs_read_mixed(const RomSeg* segs, unsigned n, const uint8_t* block, uint32_t addr, uint8_t* out, uint32_t len, RsSdFn sd, void* ctx);

/* Start of the first segment after addr, or 0xFFFFFFFF when none. */
uint32_t rs_next(const RomSeg* segs, unsigned n, uint32_t addr);

#endif
