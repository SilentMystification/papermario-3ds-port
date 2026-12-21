/* pm_romcache.c: block cache for the streamed part of the ROM (STREAM2). See pm_romcache.h. */
#include "pm_romcache.h"

static int rc_slot_of(const RomCache* c, uint32_t base) {
    for (uint32_t i = 0; i < c->nslots; i++) if (c->tag[i] == base) return (int)i;
    return -1;
}

static int rc_is_prot(const RomCache* c, uint32_t base) {
    for (uint32_t i = 0; i < c->nprot; i++) if (c->prot[i] == base) return 1;
    return 0;
}

/* Victim: an empty slot, else the least recently used unpinned slot. A warm (warm != 0) never takes a protected slot. -1 when none. */
static int rc_victim(const RomCache* c, int warm) {
    int best = -1, best_prot = -1;
    for (uint32_t i = 0; i < c->nslots; i++) {
        if (c->tag[i] == RC_EMPTY) return (int)i;
        if (c->pin[i]) continue;
        if (rc_is_prot(c, c->tag[i])) {
            if (!warm && (best_prot < 0 || c->lru[i] < c->lru[best_prot])) best_prot = (int)i;
            continue;
        }
        if (best < 0 || c->lru[i] < c->lru[best]) best = (int)i;
    }
    return best >= 0 ? best : best_prot; /* a demand read may take a protected slot when nothing else is free */
}

static int rc_load_mode(RomCache* c, uint32_t base, int* out_slot, int warm) {
    int s = rc_slot_of(c, base);
    if (s >= 0) { *out_slot = s; return 0; }
    s = rc_victim(c, warm);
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

static int rc_load(RomCache* c, uint32_t base, int* out_slot) { return rc_load_mode(c, base, out_slot, 0); }

int rc_protect(RomCache* c, uint32_t addr, uint32_t len) {
    uint32_t base, end;
    if (!c || !len || addr >= c->rom_size) return -1;
    end = addr + len;
    if (end > c->rom_size || end < addr) end = c->rom_size;
    for (base = addr & ~(c->slot_bytes - 1u); base < end; base += c->slot_bytes) {
        if (rc_is_prot(c, base)) continue;
        if (c->nprot >= RC_MAX) return -1;
        c->prot[c->nprot++] = base;
    }
    return 0;
}

void rc_protect_clear(RomCache* c) {
    if (c) c->nprot = 0;
}

int rc_warm(RomCache* c, uint32_t addr, uint32_t len) {
    uint32_t base, end;
    int s;
    if (!c || !len || addr >= c->rom_size) return -1;
    end = addr + len;
    if (end > c->rom_size || end < addr) end = c->rom_size;
    for (base = addr & ~(c->slot_bytes - 1u); base < end; base += c->slot_bytes) {
        if (rc_load_mode(c, base, &s, 1) != 0) return -1;
    }
    return 0;
}

int rc_init(RomCache* c, uint8_t* mem, uint32_t slot_bytes, uint32_t nslots, uint32_t rom_size, RcReadFn rd, void* ctx) {
    uint32_t shift = 0;
    if (!c || !mem || !rd || nslots == 0u || nslots > RC_MAX || slot_bytes == 0u || (slot_bytes & (slot_bytes - 1u))) return -1;
    while ((1u << shift) != slot_bytes) shift++;
    c->mem = mem; c->slot_bytes = slot_bytes; c->slot_shift = shift; c->nslots = nslots; c->rom_size = rom_size;
    c->rd = rd; c->ctx = ctx; c->clock = 0; c->hits = 0; c->misses = 0; c->read_bytes = 0; c->nprot = 0;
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

void rc_unpin_all(RomCache* c) {
    if (!c) return;
    for (uint32_t i = 0; i < c->nslots; i++) c->pin[i] = 0;
}
