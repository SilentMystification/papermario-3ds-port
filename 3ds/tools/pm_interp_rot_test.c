/* pm_interp_rot_test.c: CULL9 task 2 matrix pair unit. Six objects at one site (node 11,5): h_mon1 and h_mon2 (baked, under an
 * ancestor whose matrix changes every frame) and the pooled bushes o182..o185 (matrix changes every frame: shake). Frame 2 culls
 * bush 3 (not recorded); frame 3 brings it back (no previous value: must not pair). Frame 4 is a stable step with equal counts.
 * Each step is lerped at t = 0.5 and each object is checked: a pair must be its own lerp (all 16 entries, exact: the values are
 * integers); no pair must be NULL (drawn with its live matrix). Frame 4 must pair all six objects (else the unit is vacuous).
 * Seeded fault (-DROT_SEED_FAULT): frame 4 records bush 3 with bush 4's matrix. The unit must then print bad.
 * Prints `interp_rot ok` or `interp_rot bad <n>`. Exit 1 when bad > 0. */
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

#define SITE_R 0x2002u
#define NOBJ 6

PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_interp_drop_keys(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }

/* 0 h_mon1, 1 h_mon2, 2..5 bushes o182..o185 */
static Mtx objs[NOBJ];
static float live[NOBJ][4][4]; /* the matrix of each object in the step being recorded */

/* the matrix of object i at frame f: all 16 entries distinct integers (exact in float, exact half sums) */
static void make_mtx(int i, int f, float m[4][4]) {
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) m[r][c] = (float)(i * 1000 + f * 100 + r * 4 + c);
}

static float prevM[NOBJ][4][4];
static int prevHas[NOBJ];

static int check_step(const int curHas[NOBJ], int* paired, int* bad) {
    for (int i = 0; i < NOBJ; i++) {
        if (!curHas[i]) continue;
        const float (*r)[4] = pm_interp_find(&objs[i]);
        if (!prevHas[i]) { if (r) (*bad)++; continue; } /* no own previous matrix: no pair */
        if (!r) continue; /* unpaired: drawn with the live matrix */
        (*paired)++;
        for (int a = 0; a < 4; a++)
            for (int b = 0; b < 4; b++) {
                float want = 0.5f * (prevM[i][a][b] + live[i][a][b]);
                if (r[a][b] != want) { (*bad)++; break; }
            }
    }
    return 0;
}

static int run_step(const int curHas[NOBJ], int f, int* paired, int* bad, int seed_fault) {
    pm_interp_start();
    pm_interp_open(11, 5);
    pm_interp_site = SITE_R;
    for (int i = 0; i < NOBJ; i++) {
        if (!curHas[i]) continue;
        make_mtx(i, f, live[i]);
        float mf[4][4];
        int src = i;
        if (seed_fault && i == 3) { src = 4; } /* seeded wrong pair: bush 3 records bush 4's matrix */
        make_mtx(src, f, mf);
        pm_interp_record(mf, (void*)&objs[i]);
    }
    pm_interp_close();
    pm_interp_lerp(0.5f);
    check_step(curHas, paired, bad);
    pm_interp_stop();
    for (int i = 0; i < NOBJ; i++) {
        prevHas[i] = curHas[i];
        if (curHas[i]) memcpy(prevM[i], live[i], sizeof prevM[i]);
    }
    return 0;
}

int main(void) {
    int bad = 0, paired4 = 0;
    const int all[NOBJ] = { 1, 1, 1, 1, 1, 1 };
    const int cull3[NOBJ] = { 1, 1, 1, 0, 1, 1 };
    int p = 0;
    run_step(all, 1, &p, &bad, 0);            /* frame 1: no previous: nothing pairs */
    run_step(cull3, 2, &p, &bad, 0);          /* frame 2: bush 3 culled */
    run_step(all, 3, &p, &bad, 0);            /* frame 3: bush 3 back, no own previous */
    run_step(all, 4, &paired4, &bad, 0);      /* frame 4: stable, all pair */
#ifdef ROT_SEED_FAULT
    run_step(all, 5, &paired4, &bad, 1);      /* seeded: bush 3 records bush 4's matrix */
#endif
    if (paired4 < NOBJ) bad++;                /* the pair check must have run for all six */
    printf(bad ? "interp_rot bad %d\n" : "interp_rot ok\n", bad);
    return bad != 0;
}
