/* pm_romcache.c: block cache for the streamed part of the ROM (STREAM2). See pm_romcache.h. */
#include "pm_romcache.h"

static int rc_slot_of(const RomCache* c, uint32_t base) {
    for (uint32_t i = 0; i < c->nslots; i++) if (c->tag[i] == base) return (int)i;
    return -1;
}

/* Victim: an empty slot, else the least recently used unpinned slot. -1 when every slot is pinned. */
static int rc_victim(const RomCache* c) {
    int best = -1;
    for (uint32_t i = 0; i < c->nslots; i++) {
        if (c->tag[i] == RC_EMPTY) return (int)i;
        if (c->pin[i]) continue;
        if (best < 0 || c->lru[i] < c->lru[best]) best = (int)i;
    }
    return best;
}

static int rc_load(RomCache* c, uint32_t base, int* out_slot) {
    int s = rc_slot_of(c, base);
    if (s >= 0) { *out_slot = s; return 0; }
    s = rc_victim(c);
    if (s < 0) return -1;
    uint32_t n = c->slot_bytes;
    if (base + n > c->rom_size) n = c->rom_size - base;
    c->tag[s] = RC_EMPTY; /* a failed read leaves the slot empty */
    if (c->rd(c->ctx, base, c->mem + ((uint32_t)s << c->slot_shift), n) != (int)n) return -1;
    c->tag[s] = base;
    c->pin[s] = 0;
    c->read_bytes += n;
    c->misses++;
    *out_slot = s;
    return 0;
}

int rc_init(RomCache* c, uint8_t* mem, uint32_t slot_bytes, uint32_t nslots, uint32_t rom_size, RcReadFn rd, void* ctx) {
    uint32_t shift = 0;
    if (!c || !mem || !rd || nslots == 0u || nslots > RC_MAX || slot_bytes == 0u || (slot_bytes & (slot_bytes - 1u))) return -1;
    while ((1u << shift) != slot_bytes) shift++;
    c->mem = mem; c->slot_bytes = slot_bytes; c->slot_shift = shift; c->nslots = nslots; c->rom_size = rom_size;
    c->rd = rd; c->ctx = ctx; c->clock = 0; c->hits = 0; c->misses = 0; c->read_bytes = 0;
    for (uint32_t i = 0; i < RC_MAX; i++) { c->tag[i] = RC_EMPTY; c->lru[i] = 0; c->pin[i] = 0; }
    return 0;
}

int rc_read(RomCache* c, uint32_t addr, uint8_t* out, uint32_t n) {
    if (!c || !out) return -1;
    if (!n) return 0;
    if (addr >= c->rom_size || n > c->rom_size - addr) return -1;
    uint32_t done = 0;
    while (done < n) {
        uint32_t a = addr + done;
        uint32_t base = a & ~(c->slot_bytes - 1u);
        uint32_t off = a - base;
        uint32_t take = c->slot_bytes - off;
        int s;
        if (take > n - done) take = n - done;
        if (rc_slot_of(c, base) >= 0) c->hits++;
        if (rc_load(c, base, &s) != 0) return -1;
        c->lru[s] = ++c->clock;
        for (uint32_t i = 0; i < take; i++) out[done + i] = c->mem[((uint32_t)s << c->slot_shift) + off + i];
        done += take;
    }
    return 0;
}

int rc_pin(RomCache* c, uint32_t addr) {
    uint32_t base, pinned = 0;
    int s;
    if (!c || addr >= c->rom_size) return -1;
    for (uint32_t i = 0; i < c->nslots; i++) pinned += c->pin[i];
    if (pinned + 1u >= c->nslots) return -1;
    base = addr & ~(c->slot_bytes - 1u);
    if (rc_load(c, base, &s) != 0) return -1;
    c->pin[s] = 1;
    c->lru[s] = ++c->clock;
    return 0;
}
