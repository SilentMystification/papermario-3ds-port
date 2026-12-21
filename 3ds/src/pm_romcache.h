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
    uint32_t  clock;
    uint32_t  hits, misses, read_bytes;
} RomCache;

/* 0 on success. slot_bytes must be a power of two; nslots 1..RC_MAX. */
int  rc_init(RomCache* c, uint8_t* mem, uint32_t slot_bytes, uint32_t nslots, uint32_t rom_size, RcReadFn rd, void* ctx);
/* Copy n bytes at ROM address addr into out. 0 on success, -1 when a slot read failed or the range passes the ROM. */
int  rc_read(RomCache* c, uint32_t addr, uint8_t* out, uint32_t n);
/* Load the slot that holds addr and keep it resident (never evicted). 0 on success, -1 when no slot can be pinned
 * (one slot always stays unpinned for the streamed reads). */
int  rc_pin(RomCache* c, uint32_t addr);

#endif
