/* nd_flame.h: the flame mask (src/effects/flame.c), computed on the CPU with the RDP arithmetic (nd_flame.c). */
#ifndef ND_FLAME_H
#define ND_FLAME_H
#include <stdint.h>

/* One frame of the two passes of D_09000918_3544C8 + D_090009E0_354590. noise and shape: 32 x 64 I texels, one byte each. uls, ult: the noise
 * tile origin (10.2). mask: D_800B3AE0 (written). flame: D_800B32E0 (the last frame in, this frame out). */
void nd_flame_step(const uint8_t* noise, const uint8_t* shape, int uls, int ult, uint8_t* mask, uint8_t* flame);
/* Game side, once per game frame with a flame: records the step into the frame stream. */
void nd_flame_rec(uint32_t uls, uint32_t ult);
/* Walker side. rec[0]: the step number, rec[1]: uls | ult << 16. A step number runs once, also when its stream is walked again. */
void nd_flame_run(const uint32_t* rec);
#endif
