/* INTERP10: the texture scroll shift of pm_interp.c. A scroll value that moves 12 per step (wrap 2048) gives a shift of -6 at t = 0.5.
 * A wrap from 2040 to 4 is the same 12 step (short way), so the shift is -6 and not 1018. A y value that moves -12 across its wrap
 * (4 to 2040) gives +6. An unchanged value gives 0. Prints `interp10 ok` or `interp10 bad <b>`. --fault is the build with SCROLL_FAULT. */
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
void pm_log_w(const char* fmt, ...) { (void)fmt; }

static int bad;
static void expect(const char* what, int got, int want) {
    if (got != want) { bad++; printf("%s got %d want %d\n", what, got, want); }
}

int main(void) {
    static int keyx, keyy, keyz;
    int ds, dt;
    unsigned sx, sy, sz;
    /* step 1: x 2040, y 4 */
    pm_interp_start();
    sx = pm_scroll_rec(&keyx, 17, 2040, 0, 2048, 2048);
    sy = pm_scroll_rec(&keyy, 18, 0, 4, 2048, 2048);
    sz = pm_scroll_rec(&keyz, 19, 100, 100, 2048, 2048);
    expect("slot x", (int)sx, 1);
    expect("slot y", (int)sy, 2);
    pm_interp_lerp(0.5f);
    pm_interp_stop();
    /* step 2: x 4 (wrapped from 2040 by +12), y 2040 (wrapped from 4 by -12), z unchanged */
    pm_interp_start();
    sx = pm_scroll_rec(&keyx, 17, 4, 0, 2048, 2048);
    sy = pm_scroll_rec(&keyy, 18, 0, 2040, 2048, 2048);
    sz = pm_scroll_rec(&keyz, 19, 100, 100, 2048, 2048);
    /* a second record of x in the same step keeps the previous step's value */
    pm_scroll_rec(&keyx, 17, 4, 0, 2048, 2048);
    pm_interp_lerp(0.5f);
    pm_scroll_shift(sx, &ds, &dt);
    expect("x shift", ds, -6);
    expect("x t shift", dt, 0);
    pm_scroll_shift(sy, &ds, &dt);
    expect("y shift", dt, 6);
    expect("y s shift", ds, 0);
    pm_scroll_shift(sz, &ds, &dt);
    expect("z shift s", ds, 0);
    expect("z shift t", dt, 0);
    pm_interp_stop();
    /* step 3: no record of x: its slot is stale, so no shift */
    pm_interp_start();
    pm_interp_lerp(0.5f);
    pm_scroll_shift(sx, &ds, &dt);
    expect("stale x shift", ds, 0);
    pm_interp_stop();
    /* no slot: 0 and no shift */
    expect("slot 0", pm_scroll_shift(0u, &ds, &dt), 0);
    printf(bad ? "interp10 bad %d\n" : "interp10 ok\n", bad);
    return bad ? 1 : 0;
}
