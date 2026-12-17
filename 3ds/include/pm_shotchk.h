#ifndef PM_SHOTCHK_H
#define PM_SHOTCHK_H
/* TOOLDET3: a shot read is lost when the DMA copy did not land. dump_shot fills the linear buffer with a pattern byte first, so a
 * copy that never wrote the buffer leaves every byte at the pattern. Returns 1 when all n bytes equal pat, else 0.
 * SHOTCHK_FAULT (host test only) seeds a fault: it tests the first byte only. */
static inline int shot_lost(const unsigned char* p, unsigned n, unsigned char pat) {
#ifdef SHOTCHK_FAULT
    return n > 0 && p[0] == pat;
#else
    unsigned i;
    for (i = 0; i < n; i++)
        if (p[i] != pat) return 0;
    return n > 0;
#endif
}
/* TOOLDET4: FNV-1a 32 bit over n bytes. The shot log holds it, so two shots of equal bytes give equal hashes. */
static inline unsigned shot_fnv(const unsigned char* p, unsigned n) {
    unsigned h = 2166136261u, i;
#ifdef SHOTCHK_FAULT2
    for (i = 0; i + 1 < n; i++) { h ^= p[i]; h *= 16777619u; } /* host test only: skips the last byte */
#else
    for (i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
#endif
    return h;
}
/* TOOLDET7: 1 when all n bytes are 0 (the clear value of the colour target), else 0. A zero target is no scene picture. */
static inline int shot_zero(const unsigned char* p, unsigned n) {
#ifdef SHOTCHK_FAULT3
    return n > 0 && p[0] == 0; /* host test only: tests the first byte only */
#else
    unsigned i;
    for (i = 0; i < n; i++)
        if (p[i] != 0) return 0;
    return n > 0;
#endif
}
/* TOOLDET11: a readback is stale when its hash equals the hash of the previous shot and the frame drew (draws > 0). 1 = stale.
 * SHOTCHK_FAULT5 (host test only) drops the draws test. */
static inline int shot_stale(unsigned h, unsigned prev_h, int prev_ok, unsigned draws) {
#ifdef SHOTCHK_FAULT5
    return prev_ok && h == prev_h;
#else
    return prev_ok && draws > 0 && h == prev_h;
#endif
}
#endif
