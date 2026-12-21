/* ASSETS11: one single-precision rounding per operation. The shape converter (nd_dlc.c, nd_seam.c) must give the same bits on every
 * float unit: the ARM VFP of the console rounds each single-precision operation to float, the PC reference is SSE (-msse2 -mfpmath=sse),
 * and an x87 build keeps extended intermediates in an expression unless each result is stored. nd_f32(x) stores x to a volatile float,
 * so the value is a float on every unit. Wrap each product and each partial sum of a converter expression. */
#ifndef ND_F32_H
#define ND_F32_H
static inline float nd_f32(float x) { volatile float t = x; return t; }
#endif
