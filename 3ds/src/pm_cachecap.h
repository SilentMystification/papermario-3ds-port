/* pm_cachecap.h: runtime sizes of the RAM caches (BUDGET5). Pure C: no game headers, no malloc, no division.
 * Replaces the fixed caps: pm_tex.c texture slot count (SLOTS 1024), pm_dspaud.c sample cache (1536 KB), pm_fxgfx.c copies (FXG_CAP 128 KB).
 *
 * Rule: budget = heap_free - reserve_floor (pm_mem.c pm_reserve_floor_bytes, 3458 KB), 0 when the floor is not below the free heap.
 *   share    = budget >> shift                  (a byte cap; never below the old fixed size)
 *   count    = largest power of two n in [lo, hi] with n * unit <= budget, lo when none fits (a slot count)
 * The old fixed value is always the floor, so a build never gets smaller than before. Only shifts and multiplies are used.
 */
#ifndef PM_CACHECAP_H
#define PM_CACHECAP_H

/* Bytes one texture slot costs in RAM: the Slot record plus its index links (hb_next, hb_of, sh_next, slot_scene, bits). pm_tex.c
 * checks sizeof(Slot) + 24 <= this value at compile time. */
#define PM_TEX_SLOT_BYTES 192u
#define PM_TEX_SLOTS_OLD  1024u  /* the fixed slot count before BUDGET5 (SLOT1: peak live 497 x 1.5, next power of two) */
#define PM_TEX_SLOTS_MAX  2048u  /* upper bound: 4 x the old peak live count; keeps the 16-bit index links */
#define PM_CAP_SHIFT_SHARE 4u    /* a cache share is 1/16 of the budget */
#define PM_DSP_CACHE_OLD  (1536u * 1024u)
#define PM_FXG_CAP_OLD    (128u * 1024u)

static inline unsigned pm_cap_budget(unsigned heap_free, unsigned floor) {
    return heap_free > floor ? heap_free - floor : 0u;
}

/* budget >> shift, but never below old. */
static inline unsigned pm_cap_share(unsigned heap_free, unsigned floor, unsigned shift, unsigned old) {
    unsigned s = pm_cap_budget(heap_free, floor) >> shift;
    return s > old ? s : old;
}

/* Largest power of two n, lo <= n <= hi, with n * unit <= budget. lo when no larger n fits. lo and hi are powers of two. */
static inline unsigned pm_cap_pow2(unsigned budget, unsigned unit, unsigned lo, unsigned hi) {
    unsigned n = lo;
    while ((n << 1) <= hi && (n << 1) * unit <= budget) n <<= 1;
    return n;
}

#endif
