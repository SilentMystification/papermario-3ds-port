#ifndef ND_AMAP_H
#define ND_AMAP_H
#include <math.h>
/* INTERP9: the screen map of one anchored rectangle edge. A value v of the key frame (translate tK, size sK) maps to the
 * value of the interpolated frame (translate tL, size sL): tL + (v - tK) * sL / sK, rounded. A size that did not change
 * (or is 0) keeps the scale 1, so only the translate moves the edge. The division runs only when the size changed. */
static inline int nd_amap(float tL, float tK, float sL, float sK, int v) {
    float base = tL;
#ifdef AMAP_FAULT
    base = tK; /* seeded fault: the key translate in place of the L translate */
#endif
    const float r = (sL == sK || (sK > -1e-6f && sK < 1e-6f)) ? 1.f : sL / sK;
    return (int)floorf(base + ((float)v - tK) * r + 0.5f);
}
#endif
