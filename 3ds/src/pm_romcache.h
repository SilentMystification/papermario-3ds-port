/* pm_romcache.h: block cache for the streamed part of the ROM (STREAM2). Pure C: no game headers, no malloc, no division.
 * The caller owns the slot memory. A slot holds slot_bytes (a power of two, the SD piece size) of the full ROM file at the
 * slot's aligned ROM address. A read copies bytes out of the slots: a miss reads the whole slot with one sequential read.
 * Victims: an empty slot first, else the least recently used unpinned slot. A pinned slot is never evicted (hot ranges). */
#ifndef PM_ROMCACHE_H
#define PM_ROMCACHE_H

#include <stdint.h>

#define RC_MAX 64u
#define RC_EMPTY 0xFFFFFFFFu

typedef int (*RcReadFn)(void* ctx, uint32_t addr, uint8_t* out, uint32_t n); /* n bytes or -1 */

typedef struct {
    uint8_t*  mem;          /* nslots * slot_bytes */
    uint32_t  slot_bytes;   /* power of two */
    uint32_t  slot_shift;
    uint32_t  nslots;
    uint32_t  rom_size;     /* the file size: a slot never reads past it */
    RcReadFn  rd;
    void*     ctx;
    uint32_t  tag[RC_MAX];  /* aligned ROM address of the slot, RC_EMPTY when free */
    uint32_t  lru[RC_MAX];
    uint8_t   pin[RC_MAX];
    uint32_t  prot[RC_MAX]; /* STREAM4: slot bases the warm must not evict (the current map and its exits); RC_EMPTY = unused */
    uint32_t  nprot;
    uint32_t  clock;
    uint32_t  hits, misses, read_bytes;
} RomCache;

/* 0 on success. slot_bytes must be a power of two; nslots 1..RC_MAX. */
int  rc_init(RomCache* c, uint8_t* mem, uint32_t slot_bytes, uint32_t nslots, uint32_t rom_size, RcReadFn rd, void* ctx);
/* Copy n bytes at ROM address addr into out. 0 on success, -1 when a slot read failed or the range passes the ROM. */
int  rc_read(RomCache* c, uint32_t addr, uint8_t* out, uint32_t n);
/* STREAM4: protect the slots that hold the ROM range [addr, addr+len) from a warm (rc_warm) eviction. Adds the slots (up to RC_MAX
 * bases in all). Returns 0, or -1 when the protected list is full. rc_protect_clear empties it (on every map change). */
int  rc_protect(RomCache* c, uint32_t addr, uint32_t len);
void rc_protect_clear(RomCache* c);
/* STREAM4: load the slots that hold [addr, addr+len) when they are not in the cache, without evicting a protected or pinned slot.
 * Returns 0 when all of them are present, -1 when a read failed or no slot could be freed (the range is left partly loaded). */
int  rc_warm(RomCache* c, uint32_t addr, uint32_t len);
/* Load the slot that holds addr and keep it resident (never evicted). 0 on success, -1 when no slot can be pinned
 * (one slot always stays unpinned for the streamed reads). */
int  rc_pin(RomCache* c, uint32_t addr);
/* STREAM5: unpin every slot (a song change). */
void rc_unpin_all(RomCache* c);

#endif
