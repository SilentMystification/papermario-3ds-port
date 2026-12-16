#ifndef PM_ANCHOR_NEST_H
#define PM_ANCHOR_NEST_H
/* INTERP3: the nesting count of a screen anchor. Only the outermost begin opens the interpolation node and pushes the translate; an inner
 * begin (a HUD element drawn inside a shop price anchor) only counts, and only the matching outermost end closes. */
static inline int pm_anchor_nest_begin(int* n) { return (*n)++ == 0; } /* 1: the outermost begin, open the node */
static inline int pm_anchor_nest_end(int* n) { return *n > 0 && --*n == 0; } /* 1: the outermost end, close the node */
#endif
