/* FLK9: two unowned images of one call site and one size (a scrolling list of icons) keep their own partner.
 * Frame 1: icons A, B, C at y 0, 16, 32 (raster ra, rb, rc). Frame 2: A leaves the list, B at y 0, C at y 16, D enters at y 32.
 * lerp(0.5) must pair B with its own frame 1 leaf (16 -> 0, lerped y 8) and C with its own (32 -> 16, lerped y 24). D has no
 * partner (absent). Prints `flk9 ok` or `flk9 bad <n>`. Exit 1 when bad > 0.
 * Build with -DFLK9_CONTROL: the key takes raster 0 for every image (the key of the FLKRX8 commit dc1e37b62f): the run must fail. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ultra64.h"
#include "pm_port.h"

void pm_interp_start(void);
void pm_interp_stop(void);
void pm_interp_lerp(float t);
void pm_interp_open(unsigned a, unsigned b);
void pm_interp_close(void);
void pm_interp_record(float mf[4][4], void* m);
const float (*pm_interp_find(const void* m))[4];
extern unsigned pm_interp_site;
unsigned pm_img_key(unsigned call, unsigned w, unsigned h, unsigned fmt, unsigned siz, unsigned raster);

#define CALL_ICON 0x2001u /* the draw call site of the icons (PM_CALL_KEY of one line) */
#define SITE_ICON 0x2002u /* the call site of the matrix leaf (guMtxF2L in the anchor) */

PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_interp_drop_keys(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }

static Mtx dA[1], dB[1], dC[1], dD[1];
static int bad;

typedef struct { unsigned raster; int y; Mtx* dest; } Icon;

/* One step: each icon opens its anchor node (key from the image draw, idx 0) and records its translate leaf. */
static void step(const Icon* ic, int n) {
    pm_interp_start();
    for (int i = 0; i < n; i++) {
        float mf[4][4];
        memset(mf, 0, sizeof mf);
        mf[0][0] = mf[1][1] = mf[2][2] = mf[3][3] = 1.f;
        mf[3][1] = (float)ic[i].y;
#ifdef FLK9_CONTROL
        pm_interp_open(pm_img_key(CALL_ICON, 16, 16, 2, 8, 0), 0u);
#else
        pm_interp_open(pm_img_key(CALL_ICON, 16, 16, 2, 8, ic[i].raster), 0u);
#endif
        pm_interp_site = SITE_ICON;
        pm_interp_record(mf, ic[i].dest);
        pm_interp_close();
    }
}

static void expect_y(const Mtx* d, float want, const char* name) {
    const float (*r)[4] = pm_interp_find(d);
    if (!r) { bad++; printf("flk9 %s: no partner\n", name); return; }
    float dy = r[3][1] - want;
    if (dy > 0.001f || dy < -0.001f) { bad++; printf("flk9 %s: y %.3f want %.3f\n", name, r[3][1], want); }
}

int main(void) {
    const Icon f1[3] = { { 0x1000u, 0, &dA[0] }, { 0x2000u, 16, &dB[0] }, { 0x3000u, 32, &dC[0] } };
    const Icon f2[3] = { { 0x2000u, 0, &dB[0] }, { 0x3000u, 16, &dC[0] }, { 0x4000u, 32, &dD[0] } };

    step(f1, 3);
    pm_interp_stop();
    step(f2, 3);
    pm_interp_lerp(0.5f);
    expect_y(&dB[0], 8.f, "B");
    expect_y(&dC[0], 24.f, "C");
    if (pm_interp_find(&dD[0])) { bad++; printf("flk9 D: a partner for a new icon\n"); }
    pm_interp_stop();

    printf(bad ? "flk9 bad %d\n" : "flk9 ok\n", bad);
    return bad != 0;
}
