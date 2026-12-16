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
#endif
