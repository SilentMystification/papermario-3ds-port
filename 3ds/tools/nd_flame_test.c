/* FLAMESIZE: the flame mask against N64 RAM (mask_test), and the combiner plan of PM_CC_36 / PM_CC_37 (other lists use it too).
 * Shape pass: gsDPSetCombineMode(PM_CC_36, PM_CC_37). The RDP reads TEXEL1 of cycle 2 from tile 0, so the alpha is
 * (COMBINED - TEXEL0) * TEXEL0 + TEXEL0. The draw must take the general plan (not the legacy TEXEL0 * SHADE mode, which drops the
 * noise and squares the shape: the flame came out about half as large). Cycle 1 alpha is 1 or more and clamps to 1, as the PICA does. */
#include <stdio.h>
#include <string.h>
#include "nd.h"
#include "nd_api.h"
#include "nd_flame.h"
#include "nd_flame_model.h"
#include "pm_port.h"

void unpack8(unsigned c, float o[4]) { for (int i = 0; i < 4; i++) o[i] = (float)((c >> (24 - 8 * i)) & 255u) / 255.f; }

static float cl(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }
static float ab(float v) { return v < 0.f ? -v : v; }


/* The flame mask. The model (nd_flame_model.c) against N64 RAM: 3ds/tests/flame/n64_isk03.bin holds D_800B32E0 of one frame, then 8 frames
 * of (noise tile ult, D_800B3AE0, D_800B32E0), read from the running US ROM (isk_03 as demo scene 0, gopher64). The GPU pass itself is
 * compared with the same file in the emulator (switch flamevec, pm_flame.c). Here also: the data the shader reads (nd_flame.c), and one GPU
 * step per record however often the stream is walked (a 60 FPS key frame). --gpu <flamegpu.bin>: the 128 read back steps against the model. */
unsigned pm_dbg_gen;
int pm_debug_has(const char* w) { (void)w; return 0; }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
static unsigned n_step, last_phase;
void pm_flame_gpu_step(unsigned phase) { n_step++; last_phase = phase; }
static uint32_t last_rec[2];
void nd_rec_napi(NdNapiRun run, const void* rec, unsigned units) { if (run == nd_flame_run && units == 1) memcpy(last_rec, rec, 8); }

static unsigned char noise_i4[0x400], shape_i4[0x400];
static unsigned char noise8[NDFL_PIX], shape8[NDFL_PIX];

static int load(const char* path, void* dst, size_t n) {
    FILE* f = fopen(path, "rb");
    size_t r = f ? fread(dst, 1, n, f) : 0;
    if (f) fclose(f);
    if (r != n) printf("flame FAIL: cannot read %s\n", path);
    return r == n;
}

static int images(void) {
    const char* g = "ver/us/build/effects/gfx/";
    static const char* const img[4] = { "D_09000000_353BB0", "D_09000200_353DB0", "D_09000400_353FB0", "D_09000600_3541B0" };
    unsigned char* dst[4] = { noise_i4, noise_i4 + 0x200, shape_i4, shape_i4 + 0x200 };
    char path[256];
    for (int i = 0; i < 4; i++) {
        snprintf(path, sizeof path, "%s%s.png.bin", g, img[i]);
        if (!load(path, dst[i], 0x200)) return 0;
    }
    for (int i = 0; i < NDFL_PIX / 2; i++) {
        noise8[2 * i] = (noise_i4[i] >> 4) * 17; noise8[2 * i + 1] = (noise_i4[i] & 15) * 17;
        shape8[2 * i] = (shape_i4[i] >> 4) * 17; shape8[2 * i + 1] = (shape_i4[i] & 15) * 17;
    }
    return 1;
}

static int mask_test(void) {
    static unsigned char v[4 + 0x800 + 8 * (4 + 0x1000)];
    static unsigned char mask[NDFL_PIX], flame[NDFL_PIX];
    int bad = 0, rec_bad = 0;
    if (!load("3ds/tests/flame/n64_isk03.bin", v, sizeof v)) return 1;
    memcpy(flame, v + 4, 0x800);
    const unsigned char* p = v + 4 + 0x800;
    for (int f = 0; f < 8; f++, p += 4 + 0x1000) {
        uint32_t ult;
        memcpy(&ult, p, 4);
        nd_flame_step(noise8, shape8, 0, ult, mask, flame);
        for (int i = 0; i < 0x800; i++) bad += (mask[i] != p[4 + i]) + (flame[i] != p[4 + 0x800 + i]);
        nd_flame_rec(0, ult);
        nd_flame_run(last_rec);
        nd_flame_run(last_rec);
        rec_bad += n_step != (unsigned)f + 1 || last_phase != ult / 4 || (ult & 3);
    }
    printf("flame model: 8 N64 frames, bytes differing %d; record: bad %d\n", bad, rec_bad);
    return bad != 0 || rec_bad != 0;
}

/* the vertex arrays, the indices and the packed noise say what the images say, and the two draws write each texel once */
static int mesh_test(void) {
    static NdFlameVtx vm[NDFL_VMAIN], v0[NDFL_VROW0];
    static uint16_t ix[NDFL_IMAIN + NDFL_IROW0];
    static float rows[NDFL_H][4];
    static unsigned char seen[NDFL_PIX], used[NDFL_PIX];
    static const uint8_t magic[16] = { 0, 6, 1, 7, 4, 2, 5, 3, 3, 5, 2, 4, 7, 1, 6, 0 };
    int bad = 0;
    for (unsigned y = 0; y < NDFL_H; y++)
        for (unsigned x = 0; x < NDFL_W; x++) { const unsigned k = nd_flame_tile(x, y); if (k >= NDFL_PIX || used[k]++) bad++; if (!y && k < NDFL_ROW0) bad++; }
    nd_flame_mesh(shape_i4, vm, v0, ix);
    nd_flame_noise_pack(noise_i4, rows);
    for (unsigned t = 0; t < (NDFL_IMAIN + NDFL_IROW0) / 3; t++) {
        const int row0 = t >= NDFL_IMAIN / 3;
        unsigned x = 0, y = 0, ym = 0;
        for (unsigned c = 0; c < 3; c++) {
            const unsigned i = ix[3 * t + c];
            const NdFlameVtx* v = row0 ? &v0[i - 4 * NDFL_ROW0] : &vm[i];
            x = v->x; y = v->y; ym = y ? y - 1 : 0;
            const unsigned x1 = (x + 1) & 31;
            bad += i != 4 * nd_flame_tile(x, ym) + c || (row0 != !y) || v->mbc != magic[(ym & 3) * 4 + (x & 3)] + 8 * c;
            bad += v->t0 != shape8[y * 32 + x] || v->t0b != shape8[ym * 32 + x] || v->t0c != shape8[ym * 32 + x1];
            bad += v->ma != magic[(y & 3) * 4 + (x & 3)] || v->mc != magic[(ym & 3) * 4 + (x1 & 3)];
        }
        bad += seen[y * 32 + x]++ != 0;
    }
    for (int i = 0; i < NDFL_PIX; i++) bad += !seen[i];
    for (unsigned r = 0; r < NDFL_H; r++) {
        unsigned c16 = 0;
        for (unsigned i = 0; i < 4; i++) {
            const unsigned w = (unsigned)rows[r][i];
            bad += w >= (1u << 17);
            c16 |= (w >> 16) << i;
            for (unsigned k = 0; k < 4; k++) bad += ((w >> (4 * k)) & 15) * 17 != noise8[r * 32 + 4 * i + k];
        }
        bad += c16 * 17 != noise8[r * 32 + 16];
    }
    printf("flame mesh and noise pack: bad %d\n", bad);
    return bad != 0;
}

static int gpu_dump_test(const char* path) {
    static unsigned char d[(1 + 128) * NDFL_PIX], mask[NDFL_PIX], flame[NDFL_PIX];
    int bad = 0;
    if (!load(path, d, sizeof d)) return 1;
    memcpy(flame, d, NDFL_PIX);
    for (int s = 1; s <= 128; s++) {
        nd_flame_step(noise8, shape8, 0, 4 * s, mask, flame);
        for (int i = 0; i < NDFL_PIX; i++) bad += flame[i] != d[s * NDFL_PIX + i];
    }
    printf("flame GPU read back against the model: 128 steps, bytes differing %d of %d\n", bad, 128 * NDFL_PIX);
    return bad != 0;
}

int main(int argc, char** argv) {
    if (!images()) return 1;
    if (argc == 3 && !strcmp(argv[1], "--gpu")) return gpu_dump_test(argv[2]);
    const unsigned w0 = 0xfc10e5ffu, w1 = 0x2f091c12u;
    NdCombIn c;
    NdCombOut o;
    unsigned* t = c.tst;
    int bad = 0;
    memset(&c, 0, sizeof c);
    t[0] = (w0 >> 20) & 0xf; t[2] = (w0 >> 15) & 0x1f; t[1] = (w1 >> 28) & 0xf; t[3] = (w1 >> 15) & 7;
    t[4] = (w0 >> 12) & 7;   t[6] = (w0 >> 9) & 7;     t[5] = (w1 >> 12) & 7;   t[7] = (w1 >> 9) & 7;
    t[8] = (w0 >> 5) & 0xf;  t[10] = w0 & 0x1f;        t[9] = (w1 >> 24) & 0xf; t[11] = (w1 >> 6) & 7;
    t[12] = (w1 >> 21) & 7;  t[14] = (w1 >> 18) & 7;   t[13] = (w1 >> 3) & 7;   t[15] = w1 & 7;
    c.w0 = w0; c.w1 = w1; c.omode_h = 1u << 20; /* G_CYC_2CYCLE */
    c.leg_mode = 2; c.tex_on = 1; c.t1_valid = 1; c.comb_set = 1;
    nd_comb_core(&c, 0, 0, &o);
    if (!o.plan_on || !o.plan.uses_tex1) { printf("flame FAIL: the shape pass has no plan that reads TEXEL1 (leg %d)\n", o.leg); return 1; }
    pm_comb_colours(&o.plan, 0, 0, 0, 0, 0);
    for (int i = 0; i <= 255; i++) {
        for (int j = 0; j <= 255; j += 5) {
            const float a = (float)i / 255.f, b = (float)j / 255.f, sh[4] = { 1.f, 1.f, 1.f, 1.f };
            const float t0[4] = { a, a, a, a }, t1[4] = { b, b, b, b };
            float out[4];
            pm_comb_eval(&o.plan, t0, t1, sh, out);
            if (ab(out[0] - cl((a - b) * a + b)) > 1.f / 128.f || ab(out[3] - cl((1.f - a) * a + a)) > 1.f / 128.f) bad++;
        }
    }
    printf("flame shape pass combine: bad %d\n", bad);
    return (mask_test() != 0) | (mesh_test() != 0) | (bad != 0);
}
