/* pm_romseg.c: resident segments of the ROM image (STREAM3). See pm_romseg.h. */
#include "pm_romseg.h"

int rs_build(RomSeg* out, unsigned cap, const RomSeg* keep, unsigned nkeep, const uint32_t (*hot)[2], unsigned nhot,
             uint32_t alloc, uint32_t* used, uint32_t* hot_used) {
    unsigned n = 0, h, k;
    uint32_t u = 0, hot_sum = 0, prev_end = 0;
    if (!out || !used || !hot_used) return -1;
    /* hot first: every hot range is resident */
    for (h = 0; h < nhot; h++) {
        uint32_t s = hot[h][0], l = hot[h][1];
        if (l == 0u) continue;
        if (h > 0 && s < prev_end) return -1; /* not sorted or overlapping */
        if (n >= cap) return -1;
        if (l > alloc - hot_sum) return -1;   /* the hot set does not fit */
        out[n].start = s; out[n].len = l; out[n].off = u;
        n++; u += l; hot_sum += l; prev_end = s + l;
    }
    *hot_used = hot_sum;
    /* keep ranges in ROM order, skipping the hot bytes (already in the block), until the allocation is full */
    for (k = 0; k < nkeep && u < alloc; k++) {
        uint32_t cur = keep[k].start, end = keep[k].start + keep[k].len;
        for (h = 0; h < nhot && cur < end && u < alloc; h++) {
            uint32_t hs = hot[h][0], he = hs + hot[h][1];
            uint32_t b;
            if (he <= cur) continue;
            if (hs >= end) break;
            if (hs > cur) {          /* cur .. hs is not hot */
                b = hs < end ? hs : end;
                uint32_t take = b - cur;
                if (take > alloc - u) take = alloc - u;
                if (n >= cap) return -1;
                out[n].start = cur; out[n].len = take; out[n].off = u;
                n++; u += take;
            }
            cur = he;                /* skip the hot range */
        }
        if (cur < end && u < alloc) {
            uint32_t take = end - cur;
            if (take > alloc - u) take = alloc - u;
            if (n >= cap) return -1;
            out[n].start = cur; out[n].len = take; out[n].off = u;
            n++; u += take;
        }
    }
    /* sort by start (insertion; n is a few hundred at most, boot only) */
    for (unsigned i = 1; i < n; i++) {
        RomSeg t = out[i];
        unsigned j = i;
        while (j > 0 && out[j - 1].start > t.start) { out[j] = out[j - 1]; j--; }
        out[j] = t;
    }
    *used = u;
    return (int)n;
}

int rs_find(const RomSeg* segs, unsigned n, uint32_t addr) {
    unsigned lo = 0, hi = n;
    if (!n) return -1;
    while (lo < hi) { /* the last segment with start <= addr */
        unsigned m = (lo + hi) >> 1;
        if (segs[m].start <= addr) lo = m + 1; else hi = m;
    }
    if (lo == 0) return -1;
    lo--;
    return addr - segs[lo].start < segs[lo].len ? (int)lo : -1;
}

int rs_read_mixed(const RomSeg* segs, unsigned n, const uint8_t* block, uint32_t addr, uint8_t* out, uint32_t len, RsSdFn sd, void* ctx) {
    uint32_t done = 0;
    while (done < len) {
        uint32_t a = addr + done, take;
        int i = rs_find(segs, n, a);
        if (i >= 0) {
            take = segs[i].start + segs[i].len - a;
            if (take > len - done) take = len - done;
            for (uint32_t k = 0; k < take; k++) out[done + k] = block[segs[i].off + (a - segs[i].start) + k];
        } else {
            take = rs_next(segs, n, a) - a;   /* the gap up to the next segment */
            if (take > len - done) take = len - done;
            if (sd(ctx, a, out + done, take) != (int)take) return -1;
        }
        done += take;
    }
    return 0;
}

uint32_t rs_next(const RomSeg* segs, unsigned n, uint32_t addr) {
    unsigned lo = 0, hi = n;
    while (lo < hi) {
        unsigned m = (lo + hi) >> 1;
        if (segs[m].start <= addr) lo = m + 1; else hi = m;
    }
    return lo < n ? segs[lo].start : 0xFFFFFFFFu;
}

unsigned rs_cap(unsigned nkeep, unsigned nhot) { return nkeep + 2u * nhot; }

unsigned rs_cache_slots(unsigned piece) {
    unsigned nslots = 4;
    while (nslots < RS_CACHE_MAX && nslots * piece < RS_CACHE_TARGET) nslots <<= 1;
    return nslots;
}

unsigned rs_block_cap(unsigned heap, unsigned leave) { return heap > leave ? heap - leave : 0; }

unsigned rs_plan(unsigned cap, unsigned need, unsigned cache, int* streamed) {
    if (streamed) *streamed = 0;
    if (need + cache <= cap) return need;
    if (streamed) *streamed = 1;
    return cap > cache ? cap - cache : 0;
}
