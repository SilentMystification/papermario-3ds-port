/* LAG1W: winding of a palette batch. One determinant per palette entry (when the entry is made), not per triangle.
 * A triangle whose first vertex entry gives the other cull side is emitted with its index order reversed in the open batch
 * (the reversed order flips the winding), so no flush is needed.
 * Pure functions, shared by pm_gpu.c and the host test nd_wind_batch_test.c. */
#ifndef ND_WIND_BATCH_H
#define ND_WIND_BATCH_H

#include "nd_cullbox.h"

/* the winding of a palette entry (+1 or -1), made from the matrix; dets counts the determinant evaluations */
static inline int nd_entry_wind(int gvw, const float m[4][4], unsigned* dets) {
    if (dets) (*dets)++;
    return nd_wind_eff(gvw, m);
}

/* 1 when the triangle must be emitted reversed in the open batch of winding bw. w0 is the entry of its first vertex: the old rule
 * opened the batch from that entry too, so the triangle keeps the side it was drawn with (a mixed triangle included). */
static inline int nd_tri_wind_rev(int w0, int bw) { return w0 != bw; }

#endif
