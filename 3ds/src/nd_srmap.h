/* SRMAP: the stereo replay maps a recorded target address to the same place in targetR. Pure functions: the host test
 * (3ds/tools/srmap_test.c) compiles this header. A base is a pair from[k] (the target buffer) and to[k] (its targetR twin). */
#ifndef ND_SRMAP_H
#define ND_SRMAP_H
#include <stdint.h>

/* one address: a is in [from, from + n) (half-open): out = to + (a - from). Returns 1 when mapped. */
static inline int sr_map_at(uint32_t a, uint32_t n, uint32_t from, uint32_t to, uint32_t* out) {
    if (a - from >= n) return 0;
    *out = to + (a - from);
    return 1;
}
/* a single address: the first base (cv, dv, cp, dp order) that holds it; other addresses stay */
static inline uint32_t sr_map_addr(uint32_t a, uint32_t n, const uint32_t from[4], const uint32_t to[4]) {
    uint32_t r;
    for (int k = 0; k < 4; k++) if (sr_map_at(a, n, from[k], to[k], &r)) return r;
    return a;
}
/* a block [*s, *e): when the start is in a base, the block moves as one range and keeps its length (end = new start + length).
 * Returns 0 when the mapped end is below the start: the caller skips the entry. A start outside every base stays unchanged. */
static inline int sr_map_span(uint32_t* s, uint32_t* e, uint32_t n, const uint32_t from[4], const uint32_t to[4]) {
    uint32_t ns;
    for (int k = 0; k < 4; k++) if (sr_map_at(*s, n, from[k], to[k], &ns)) {
        uint32_t ne = ns + (*e - *s);
        if (ne < ns) return 0;
        *s = ns; *e = ne;
        return 1;
    }
    return 1;
}
#endif
