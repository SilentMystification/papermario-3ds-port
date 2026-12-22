/* pm_interp_cull_test.c: CULL6 pairing unit. One node (11,3) and one call site S draw 5 objects per step (values 0, 10, 20, 30, 40).
 * Step 2: the game culls object 1 (not recorded). Step 3: object 1 is back. Each step is lerped at t = 0.5 and checked per object:
 * a paired object must get 0.5 * (its own previous value + its own current value); an object with no own previous value must get no
 * pair (pm_interp_find NULL, drawn at its live matrix). An object that gets another object's previous value is a mis-pair (bad).
 * Prints `interp_cull ok` or `interp_cull bad <b>`. Exit 1 when bad > 0. */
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

#define SITE_S 0x2001u

PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_interp_drop_keys(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }

static Mtx objs[5];

static void rec(const void* d, float v) {
    float mf[4][4];
    memset(mf, 0, sizeof mf);
    mf[3][0] = v;
    pm_interp_site = SITE_S;
    pm_interp_record(mf, (void*)d);
}

/* prevV[i] / prevHas[i]: value of object i in the previous step. curV / curHas: this step (has = 0 when culled). */
static float prevV[5];
static int prevHas[5];

static int check_step(const float curV[5], const int curHas[5]) {
    int i, bad = 0;
    for (i = 0; i < 5; i++) {
        const float (*r)[4] = pm_interp_find(&objs[i]);
        if (!curHas[i]) continue;
        if (!prevHas[i]) {
            if (r) bad++; /* no own previous value: must not pair */
            continue;
        }
        if (r) {
            float want = 0.5f * (prevV[i] + curV[i]);
            if (r[3][0] != want) bad++; /* paired with another object, or not its own lerp */
        }
    }
    return bad;
}

static void run_step(const float curV[5], const int curHas[5], int* bad) {
    int i;
    pm_interp_start();
    pm_interp_open(11, 3);
    for (i = 0; i < 5; i++)
        if (curHas[i]) rec(&objs[i], curV[i]);
    pm_interp_close();
    pm_interp_lerp(0.5f);
    *bad += check_step(curV, curHas);
    pm_interp_stop();
    for (i = 0; i < 5; i++) {
        prevHas[i] = curHas[i];
        prevV[i] = curV[i];
    }
}

int main(void) {
    int bad = 0;
    /* step 1: all five, values 0 to 40. No previous step: nothing may pair. */
    const float v1[5] = { 0.f, 10.f, 20.f, 30.f, 40.f };
    const int h1[5] = { 1, 1, 1, 1, 1 };
    /* step 2: object 1 culled by the game (no record); the others moved by +2. */
    const float v2[5] = { 2.f, 0.f, 22.f, 32.f, 42.f };
    const int h2[5] = { 1, 0, 1, 1, 1 };
    /* step 3: object 1 back, all moved by +4. */
    const float v3[5] = { 4.f, 14.f, 24.f, 34.f, 44.f };
    const int h3[5] = { 1, 1, 1, 1, 1 };
    int i;

    for (i = 0; i < 5; i++) prevHas[i] = 0;
    run_step(v1, h1, &bad);
    run_step(v2, h2, &bad);
    run_step(v3, h3, &bad);
    printf(bad ? "interp_cull bad %d\n" : "interp_cull ok\n", bad);
    return bad != 0;
}
