/* FLAMEGPU: the record of the flame step and the static data of its GPU pass (pm_flame.c, 3ds/shaders/flame.v.pica). Nothing here runs
 * per texel after the first step: the mask is computed by the GPU. */
#include <string.h>
#include "nd_api.h"
#include "nd_flame.h"
#include "pm_port.h"

static uint32_t rec_n, run_n;

void nd_flame_rec(uint32_t uls, uint32_t ult) {
    /* flame_new sets the s speed to 0 and nothing changes it, and the t speed is one row: the shader reads whole rows at s = 0 */
    static int once;
    if ((uls || (ult & 3u)) && !once++) pm_log_e("flame: noise tile %u %u is not a whole row at s 0", (unsigned)uls, (unsigned)ult);
    const uint32_t rec[2] = { ++rec_n, ult >> 2 };
    nd_rec_napi(nd_flame_run, rec, 1u);
}

void nd_flame_run(const uint32_t* rec) {
    if ((int32_t)(rec[0] - run_n) <= 0) return; /* this step has run: a second walk of the stream (60 FPS key frame) */
    run_n = rec[0];
    pm_flame_gpu_step(rec[1]);
}

unsigned nd_flame_tile(unsigned x, unsigned y) {
    const unsigned r = NDFL_H - 1u - y, mx = x & 7u, my = r & 7u;
    const unsigned morton = (mx & 1u) | (my & 1u) << 1 | (mx & 2u) << 1 | (my & 2u) << 2 | (mx & 4u) << 2 | (my & 4u) << 3;
    return (r >> 3) * (NDFL_W * 8u) + (x >> 3) * 64u + morton;
}

static unsigned i4(const uint8_t* img, unsigned x, unsigned y) {
    const unsigned b = img[y * (NDFL_W / 2) + x / 2];
    return x & 1u ? b & 15u : b >> 4;
}

/* Row r in one register: component i = columns 4i..4i+3 as nibbles, plus 65536 when bit i of column 16 is set. The shader reads columns 0..16
 * (x / 2 and (x + 1) / 2 of the 32 output columns). Each value is below 2^17: exact in the 24 bit float. */
void nd_flame_noise_pack(const uint8_t* noise_i4, float out[NDFL_H][4]) {
    for (unsigned r = 0; r < NDFL_H; r++) {
        const unsigned c16 = i4(noise_i4, 16, r);
        for (unsigned i = 0; i < 4; i++) {
            unsigned v = ((c16 >> i) & 1u) << 16;
            for (unsigned k = 0; k < 4; k++) v |= i4(noise_i4, 4 * i + k, r) << (4 * k);
            out[r][i] = (float)v;
        }
    }
}

/* Vertex 4k + corner belongs to the input texel with memory index k (the last mask is read as a vertex array, one byte per vertex: the 4
 * bytes of a texel are equal). The input of output texel (x, y) is (x, max(y - 1, 0)), so rows 0 and 1 share an input: row 0 has its own
 * vertex array and draw. */
void nd_flame_mesh(const uint8_t* shape_i4, NdFlameVtx* vmain, NdFlameVtx* vrow0, uint16_t* idx) {
    static const uint8_t magic[16] = { 0, 6, 1, 7, 4, 2, 5, 3, 3, 5, 2, 4, 7, 1, 6, 0 };
    memset(vmain, 0, NDFL_VMAIN * sizeof *vmain);
    for (unsigned y = 0; y < NDFL_H; y++) {
        const unsigned ym = y ? y - 1 : 0;
        for (unsigned x = 0; x < NDFL_W; x++) {
            const unsigned k = nd_flame_tile(x, ym), x1 = (x + 1) & (NDFL_W - 1u);
            NdFlameVtx* v = y ? &vmain[4 * k] : &vrow0[4 * (k - NDFL_ROW0)];
            uint16_t* ix = &idx[y ? 3 * ((y - 1) * NDFL_W + x) : NDFL_IMAIN + 3 * x];
            for (unsigned c = 0; c < 3; c++) {
                v[c] = (NdFlameVtx){ (uint8_t)(i4(shape_i4, x, y) * 17), (uint8_t)(i4(shape_i4, x, ym) * 17), (uint8_t)(i4(shape_i4, x1, ym) * 17),
                    magic[(y & 3) << 2 | (x & 3)], (uint8_t)x, (uint8_t)y, (uint8_t)(magic[(ym & 3) << 2 | (x & 3)] + 8 * c),
                    magic[(ym & 3) << 2 | (x1 & 3)] };
                ix[c] = (uint16_t)(4 * k + c);
            }
        }
    }
}
