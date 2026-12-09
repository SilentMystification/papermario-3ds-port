/* FLAMESIZE: the flame mask against N64 RAM (mask_test), and the combiner plan of PM_CC_36 / PM_CC_37 (other lists use it too).
 * Shape pass: gsDPSetCombineMode(PM_CC_36, PM_CC_37). The RDP reads TEXEL1 of cycle 2 from tile 0, so the alpha is
 * (COMBINED - TEXEL0) * TEXEL0 + TEXEL0. The draw must take the general plan (not the legacy TEXEL0 * SHADE mode, which drops the
 * noise and squares the shape: the flame came out about half as large). Cycle 1 alpha is 1 or more and clamps to 1, as the PICA does. */
#include <stdio.h>
#include <string.h>
#include "nd.h"
#include "nd_api.h"
#include "nd_flame.h"
#include "pm_port.h"

void unpack8(unsigned c, float o[4]) { for (int i = 0; i < 4; i++) o[i] = (float)((c >> (24 - 8 * i)) & 255u) / 255.f; }

static float cl(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }
static float ab(float v) { return v < 0.f ? -v : v; }


/* The flame mask (nd_flame.c) against N64 RAM: 3ds/tests/flame/n64_isk03.bin holds D_800B32E0 of one frame, then 8 frames of (noise tile ult,
 * D_800B3AE0, D_800B32E0), read from the running US ROM (isk_03 as demo scene 0, gopher64). The runner runs through its record, and a
 * second walk of the same stream must not step the mask again (a 60 FPS key frame, and the rule that both eyes read one buffer). */
unsigned char D_800B32E0[0x800], D_800B3AE0[0x800];
unsigned char D_09000000_353BB0[0x400], D_09000400_353FB0[0x400];
unsigned pm_dbg_gen;
int pm_debug_has(const char* w) { (void)w; return 0; }
unsigned pm_ticks(void) { return 0; }
void pm_log(const char* fmt, ...) { (void)fmt; }
static unsigned n_inval;
void pm_tex_invalidate(const void* p, unsigned n) { if (p == D_800B32E0 && n == 0x800) n_inval++; }
static uint32_t last_rec[2];
void nd_rec_napi(NdNapiRun run, const void* rec, unsigned units) { if (run == nd_flame_run && units == 1) memcpy(last_rec, rec, 8); }

static int load(const char* path, void* dst, size_t n) {
    FILE* f = fopen(path, "rb");
    size_t r = f ? fread(dst, 1, n, f) : 0;
    if (f) fclose(f);
    if (r != n) printf("flame FAIL: cannot read %s\n", path);
    return r == n;
}

static int mask_test(void) {
    static unsigned char v[4 + 0x800 + 8 * (4 + 0x1000)];
    const char* g = "ver/us/build/effects/gfx/";
    static const char* const img[4] = { "D_09000000_353BB0", "D_09000200_353DB0", "D_09000400_353FB0", "D_09000600_3541B0" };
    unsigned char* dst[4] = { D_09000000_353BB0, D_09000000_353BB0 + 0x200, D_09000400_353FB0, D_09000400_353FB0 + 0x200 };
    char path[256];
    int bad = 0;
    for (int i = 0; i < 4; i++) {
        snprintf(path, sizeof path, "%s%s.png.bin", g, img[i]);
        if (!load(path, dst[i], 0x200)) return 1;
    }
    if (!load("3ds/tests/flame/n64_isk03.bin", v, sizeof v)) return 1;
    memcpy(D_800B32E0, v + 4, 0x800);
    const unsigned char* p = v + 4 + 0x800;
    for (int f = 0; f < 8; f++, p += 4 + 0x1000) {
        uint32_t ult;
        memcpy(&ult, p, 4);
        nd_flame_rec(0, ult);
        nd_flame_run(last_rec);
        nd_flame_run(last_rec);
        for (int i = 0; i < 0x800; i++) bad += (D_800B3AE0[i] != p[4 + i]) + (D_800B32E0[i] != p[4 + 0x800 + i]);
    }
    printf("flame mask: 8 N64 frames, bytes differing %d, uploads %u\n", bad, n_inval);
    return bad != 0 || n_inval != 8;
}

int main(void) {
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
    return (mask_test() != 0) | (bad != 0);
}
