/* INTERP12: the sky scroll (background.c, PM_SCROLL_S) through the pm_interp.c scroll shift. The sky texel of screen x is
 * x - minX - xOff (mod maxX), drawn by two rectangles: A (x in [minX, minX + xOff)) with s = (maxX - xOff) * 32 and B (from minX + xOff)
 * with s = 0. The record value is -xOff * 32 (wrap maxX * 32). This test checks, for every screen pixel of both rectangles, that the
 * shifted texel equals the interpolated texel x - minX - xOffInterp (mod maxX), with 1/32 texel units. Cases: a short way wrap up (250 to 4),
 * a short way wrap down (4 to 250), a plain step at t = 0.25, and no change (shift 0, texels of the key pass).
 * Prints `interp12 ok` or `interp12 bad <b>`. The build with -DSCROLL_FAULT (no short way) must fail. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ultra64.h"
#include "pm_port.h"

void pm_interp_start(void);
void pm_interp_stop(void);
void pm_interp_lerp(float t);
unsigned pm_scroll_rec(const void* key, unsigned idx, int s, int t, int ws, int wt);
int pm_scroll_shift(unsigned slot, int* ds, int* dt);
void pm_interp_drop_keys(void) { }
PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }

static int bad;
static int keys[8];

/* one case: the sky offset goes xp to xc in one step, the lerp at t. xi is the interpolated offset in texels (integer here).
 * wantDs is the shift in 1/32 texel. Each pixel of both rectangles is checked mod maxX * 32. */
static void sky_case(const char* name, int key, int minX, int maxX, int xp, int xc, float t, int xi, int wantDs) {
    const int m = maxX * 32;
    int ds, dt, x, cbad = 0;
    unsigned slot;
    pm_interp_start();
    pm_scroll_rec(&keys[key], 1, -xp * 32, 0, m, 32 * 32);
    pm_interp_lerp(t);
    pm_interp_stop();
    pm_interp_start();
    slot = pm_scroll_rec(&keys[key], 1, -xc * 32, 0, m, 32 * 32);
    pm_interp_lerp(t);
    pm_scroll_shift(slot, &ds, &dt);
    pm_interp_stop();
    if (ds != wantDs || dt != 0) { bad++; printf("%s shift ds %d dt %d want ds %d dt 0\n", name, ds, dt, wantDs); }
    for (x = minX; x < minX + maxX; x++) {
        int base, xl, texel, want, d;
        if (x < minX + xc) { base = (maxX - xc) * 32 + ds; xl = minX; }
        else { base = ds; xl = minX + xc; }
        texel = base + (x - xl) * 32;
        want = (x - minX) * 32 - xi * 32;
        d = ((texel - want) % m + m) % m;
        if (d != 0) cbad++;
    }
    if (cbad) { bad += cbad; printf("%s pixels bad %d\n", name, cbad); }
}

int main(void) {
    /* wrap up: 250 to 4 is +10 the short way; t = 0.5 gives the texel offset 255 and the shift +5 texels (160) */
    sky_case("wrap up", 0, 3, 256, 250, 4, 0.5f, 255, 160);
    /* wrap down: 4 to 250 is -10 the short way; the interpolated offset is -1 (255), the shift -5 texels (-160) */
    sky_case("wrap down", 1, 3, 256, 4, 250, 0.5f, 255, -160);
    /* plain step: 100 to 104 at t = 0.25, offset 101, shift +3 texels (96) */
    sky_case("plain", 2, 0, 296, 100, 104, 0.25f, 101, 96);
    /* no change: the same offset in both steps, shift 0 and the key texels */
    sky_case("same", 3, 0, 296, 100, 100, 0.5f, 100, 0);
    /* no slot: 0 and no shift */
    {
        int ds, dt;
        if (pm_scroll_shift(0u, &ds, &dt) != 0 || ds != 0 || dt != 0) { bad++; printf("slot 0 shift\n"); }
    }
    printf(bad ? "interp12 bad %d\n" : "interp12 ok\n", bad);
    return bad ? 1 : 0;
}
