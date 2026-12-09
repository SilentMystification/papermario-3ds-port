/* nd_flame.h: the flame mask D_800B32E0 (src/effects/flame.c), computed on the GPU (3ds/shaders/flame.v.pica, pm_flame.c). */
#ifndef ND_FLAME_H
#define ND_FLAME_H
#include <stdint.h>

enum {
    NDFL_W = 32, NDFL_H = 64, NDFL_PIX = NDFL_W * NDFL_H,
    NDFL_ROW0 = NDFL_PIX - 256,            /* memory index of the first texel of the tile row that holds game row 0 */
    NDFL_VMAIN = 4 * NDFL_PIX, NDFL_VROW0 = 4 * 256,
    NDFL_IMAIN = 3 * NDFL_W * (NDFL_H - 1), NDFL_IROW0 = 3 * NDFL_W,
};
/* one vertex of the step: the layout the shader reads (v1 and v2) */
typedef struct { uint8_t t0, t0b, t0c, ma, x, y, mbc, mc; } NdFlameVtx;

/* Game side, once per game frame with a flame: records the step into the frame stream. */
void nd_flame_rec(uint32_t uls, uint32_t ult);
/* Walker side. rec[0]: the step number, rec[1]: the noise scroll in rows. A step number runs once, also when its stream is walked again. */
void nd_flame_run(const uint32_t* rec);

/* Memory index of texel (x, y) of the 32 x 64 mask render target (8 x 8 tiles in Morton order, game row 0 in the last memory row). */
unsigned nd_flame_tile(unsigned x, unsigned y);
/* The static data of the shader. noise and shape: the 32 x 64 I4 images. */
void nd_flame_noise_pack(const uint8_t* noise_i4, float out[NDFL_H][4]);
void nd_flame_mesh(const uint8_t* shape_i4, NdFlameVtx* vmain, NdFlameVtx* vrow0, uint16_t* idx);

/* pm_flame.c */
void pm_flame_gpu_init(void);               /* the two mask render targets, before the texture cache takes the VRAM */
void pm_flame_gpu_step(unsigned phase);     /* walker side: one step, one GPU pass of 2 draws */
void pm_flame_gpu_frame(void);              /* frame begin: the newest mask stands for D_800B32E0 */
#endif
