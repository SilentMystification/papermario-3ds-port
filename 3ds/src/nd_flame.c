/* FLAMESIZE: the flame mask D_800B32E0 as the RDP makes it, on the CPU. The mask feeds back into itself and its two passes need the 9 bit
 * combiner (values past 1.0 stay, a multiplier past 1.0 is negative) and the magic square dither, which the PICA does not have. 32 x 64
 * texels, once per game frame: 8192 combiner pixels. The GPU only samples the result, so both eyes and a repeated walk read one buffer.
 * Checked byte for byte against N64 RAM (3ds/tools/nd_flame_test.c). */
#include <string.h>
#include "nd_api.h"
#include "nd_flame.h"

#define FW 32
#define FH 64

/* magic square: the colour and alpha dither of D_09000918 (G_CD_MAGICSQ, G_AD_PATTERN) */
static const uint8_t magic[16] = { 0, 6, 1, 7, 4, 2, 5, 3, 3, 5, 2, 4, 7, 1, 6, 0 };

/* the 9 bit inputs: a, b and d read 0x180..0x1ff as negative, the multiplier c reads 0x100..0x1ff as negative */
static inline int ext(int v) { v &= 0x1ff; return (v & 0x180) == 0x180 ? v - 0x200 : v; }
static inline int sgn(int v) { return ((v & 0x1ff) ^ 0x100) - 0x100; }
static inline int comb(int a, int b, int c, int d) { return (((ext(a) - ext(b)) * sgn(c) + ext(d) * 256 + 0x80) >> 8) & 0x1ff; }
static inline int clamp9(int v) { return v <= 0xff ? v : v < 0x180 ? 0xff : 0; }
static inline int dither(int c, int m) { return (c & 7) > m ? (c > 247 ? 255 : (c & 0xf8) + 8) : c; }

/* The shape pass: D_800B3AE0 = (shape, noise) blended over black (PM_CC_36, PM_CC_37, G_RM_CLD_SURF2). Tile 1 is the noise: s shift 1,
 * s wraps at 32, t mirrors at 64, three point filter. */
static void shape_pass(const uint8_t* noise, const uint8_t* shape, int uls, int ult, uint8_t* mask) {
    for (int y = 0; y < FH; y++) {
        const int t = y * 32 - ult * 8, ti = t >> 5, tf = t & 31;
        const int r0 = ((ti & 64) ? ~ti : ti) & 63, r1 = (((ti + 1) & 64) ? ~(ti + 1) : ti + 1) & 63;
        for (int x = 0; x < FW; x++) {
            const int s = x * 16 - uls * 8, si = s >> 5, sf = s & 31;
            const int n00 = noise[r0 * FW + (si & 31)], n10 = noise[r0 * FW + ((si + 1) & 31)];
            const int n01 = noise[r1 * FW + (si & 31)], n11 = noise[r1 * FW + ((si + 1) & 31)];
            const int t1 = sf + tf >= 32 ? n11 + (((32 - sf) * (n01 - n11) + (32 - tf) * (n10 - n11) + 16) >> 5)
                                         : n00 + ((sf * (n10 - n00) + tf * (n01 - n00) + 16) >> 5);
            const int t0 = shape[y * FW + x], m = magic[(y & 3) << 2 | (x & 3)];
            const int col = clamp9(comb(t0, t1, t0, t1));
            const int a1 = comb(0x100, t0, t1, 0x100);
            int a = clamp9(comb(a1, t0, t0, t0)) + m;
            if (a > 255) a = 255;
            mask[y * FW + x] = (uint8_t)dither(a == 255 ? col : (col * (a >> 3)) >> 5, m);
        }
    }
}

/* One of the three blur rectangles: flame = mask + the flame shifted by (dx, dy) texels (PM_CC_38, PM_CC_39, K4 92, prim alpha 120,
 * env alpha 164). The shifted image wraps in s and clamps in t. src is the image as loaded before the rectangle. */
static void blur_pass(const uint8_t* mask, const uint8_t* src, int dx, int dy, uint8_t* out) {
    for (int y = 0; y < FH; y++) {
        const uint8_t* row = src + (y >= dy ? y - dy : 0) * FW;
        for (int x = 0; x < FW; x++) {
            const int t0 = mask[y * FW + x], t1 = row[(x - dx) & 31];
            const int c1 = comb(t1, 92, 120, t0), a1 = comb(t0, t1, 164, 164);
            out[y * FW + x] = (uint8_t)dither(clamp9(comb(t0, 92, a1, c1)), magic[(y & 3) << 2 | (x & 3)]);
        }
    }
}

void nd_flame_step(const uint8_t* noise, const uint8_t* shape, int uls, int ult, uint8_t* mask, uint8_t* flame) {
    uint8_t tmp[FW * FH];
    shape_pass(noise, shape, uls, ult, mask);
    blur_pass(mask, flame, 1, 0, tmp);
    blur_pass(mask, tmp, 31, 0, flame);
    memcpy(tmp, flame, sizeof tmp);
    blur_pass(mask, tmp, 0, 1, flame);
}

#include "pm_port.h"
#include "pm_tex.h"

extern unsigned char D_800B32E0[], D_800B3AE0[];
extern unsigned char D_09000000_353BB0[], D_09000400_353FB0[]; /* each 32 x 64 I4: the 32 x 32 images 0000 + 0200 and 0400 + 0600 */

static uint32_t rec_n, run_n;

void nd_flame_rec(uint32_t uls, uint32_t ult) {
    const uint32_t rec[2] = { ++rec_n, (uls & 0xffffu) | ult << 16 };
    nd_rec_napi(nd_flame_run, rec, 1u);
}

static void expand(const unsigned char* i4, uint8_t* o) {
    for (int i = 0; i < FW * FH / 2; i++) {
        o[2 * i] = (uint8_t)((i4[i] >> 4) * 17);
        o[2 * i + 1] = (uint8_t)((i4[i] & 15) * 17);
    }
}

void nd_flame_run(const uint32_t* rec) {
    static uint8_t noise[FW * FH], shape[FW * FH];
    if ((int32_t)(rec[0] - run_n) <= 0) return; /* this step has run: a second walk of the stream (60 FPS key frame) */
    if (!run_n) { expand(D_09000000_353BB0, noise); expand(D_09000400_353FB0, shape); }
    run_n = rec[0];
    const unsigned t0 = pm_ticks();
    nd_flame_step(noise, shape, (int)(rec[1] & 0xffffu), (int)(rec[1] >> 16), D_800B3AE0, D_800B32E0);
    if (PMDL("offcen") && (run_n & 63u) == 1u) pm_log("flamecpu step %u ticks %u", (unsigned)run_n, pm_ticks() - t0);
    pm_tex_invalidate(D_800B32E0, FW * FH);
}
