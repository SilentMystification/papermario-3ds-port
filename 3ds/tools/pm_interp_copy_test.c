/* IMOV1: pm_interp_copy (dst = *src with an interp leaf) over two frames against the expected lerp.
 * Frame 0 and frame 1 copy the same pair of dests (d, s). Lerp t = 0.5 pairs them.
 * Prints `icopy frames 2 bad <b>`. Exit 1 when bad > 0.
 * --fault: XOR 1 into the expected element [0][0] of d1 (bad must be above 0). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ultra64.h"
#include "pm_port.h"

void pm_interp_start(void);
void pm_interp_stop(void);
void pm_interp_close(void);
void pm_interp_open(unsigned a, unsigned b);
void pm_interp_lerp(float t);
void pm_interp_copy(void* dst, const void* src);
const float (*pm_interp_find(const void* m))[4];

PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_interp_drop_keys(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }

/* pm_gu.c:40-50 guMtxF2L body without the record. */
static void pack(float mf[4][4], Mtx* m) {
    u32* ai = (u32*)m->m;
    u32* af = ai + 8;
    int i, j;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 2; j++) {
            s32 e1 = (s32)(mf[i][j * 2] * 65536.f);
            s32 e2 = (s32)(mf[i][j * 2 + 1] * 65536.f);
            *ai++ = ((u32)e1 & 0xffff0000u) | (((u32)e2 >> 16) & 0xffffu);
            *af++ = (((u32)e1 << 16) & 0xffff0000u) | ((u32)e2 & 0xffffu);
        }
    }
}

/* The unpack of pm_interp.c pm_interp_copy (same as nd_mtx.c elem). */
static void unp(const Mtx* src, float d[4][4]) {
    const u32* w = (const u32*)src;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            const int i = r * 2 + (c >> 1);
            const unsigned sh = (c & 1) ? 0u : 16u;
            const s16 ip = (s16)((w[i] >> sh) & 0xffffu);
            const u16 fp = (u16)((w[i + 8] >> sh) & 0xffffu);
            d[r][c] = (float)(s32)(((u32)(s32)ip << 16) | fp) * (1.f / 65536.f);
        }
}

static void make(float mf[4][4], int seed) {
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) mf[r][c] = (float)((r * 5 + c * 3 + seed * 7) % 13) * 0.37f - 2.1f;
}

static int same_bits(const float* a, const float* b, int n) { return memcmp(a, b, sizeof(float) * n) == 0; }

int main(int argc, char** argv) {
    int fault = argc > 1 && strcmp(argv[1], "--fault") == 0;
    float a0[4][4], a1[4][4], st[4][4];
    float u0[4][4], u1[4][4], us[4][4], e[4][4];
    Mtx src0, src1, stc, d0, s0, d1, s1;
    unsigned bad = 0;

    make(a0, 1);
    make(a1, 4);
    make(st, 9);
    pack(a0, &src0);
    pack(a1, &src1);
    pack(st, &stc);
    unp(&src0, u0);
    unp(&src1, u1);
    unp(&stc, us);

    /* Frame 0 */
    pm_interp_start();
    pm_interp_open(1, 0);
    pm_interp_copy(&d0, &src0);
    pm_interp_copy(&s0, &stc);
    pm_interp_close();
    pm_interp_lerp(0.5f);
    pm_interp_stop();

    /* Frame 1 */
    pm_interp_start();
    pm_interp_open(1, 0);
    pm_interp_copy(&d1, &src1);
    pm_interp_copy(&s1, &stc);
    pm_interp_close();
    pm_interp_lerp(0.5f);

    /* d1 holds the src bytes */
    if (memcmp(&d1, &src1, sizeof(Mtx)) != 0) bad++;

    /* the table: d1 = lerp(frame 0 d, frame 1 d) */
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) e[r][c] = (1.f - 0.5f) * u0[r][c] + 0.5f * u1[r][c];
    if (fault) {
        unsigned bits;
        memcpy(&bits, &e[0][0], sizeof bits);
        bits ^= 1u;
        memcpy(&e[0][0], &bits, sizeof bits);
    }
    {
        const float (*got)[4] = pm_interp_find(&d1);
        if (!got) bad++;
        else
            for (int r = 0; r < 4; r++)
                if (!same_bits(got[r], e[r], 4)) bad++;
    }

    /* s1 = unp(pack(ST)) (both frames copy ST, so the lerp is ST) */
    {
        const float (*got)[4] = pm_interp_find(&s1);
        if (!got) bad++;
        else
            for (int r = 0; r < 4; r++)
                if (!same_bits(got[r], us[r], 4)) bad++;
    }

    /* d0 is not in the new frame, so it is not in the table */
    if (pm_interp_find(&d0)) bad++;

    pm_interp_stop();
    printf("icopy frames 2 bad %u\n", bad);
    return bad > 0 ? 1 : 0;
}
