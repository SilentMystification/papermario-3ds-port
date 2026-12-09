/* nd_flame_model.h: the host reference model of the flame mask (nd_flame_model.c). */
#ifndef ND_FLAME_MODEL_H
#define ND_FLAME_MODEL_H
#include <stdint.h>

/* One frame of the two passes of D_09000918_3544C8 + D_090009E0_354590. noise and shape: 32 x 64 I texels, one byte each. uls, ult: the noise
 * tile origin (10.2). mask: D_800B3AE0 (written). flame: D_800B32E0 (the last frame in, this frame out). */
void nd_flame_step(const uint8_t* noise, const uint8_t* shape, int uls, int ult, uint8_t* mask, uint8_t* flame);
#endif
