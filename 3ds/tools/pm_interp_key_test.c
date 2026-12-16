/* INTERP8: the leaf key of pm_interp.c is (node, call site, occurrence of the site in the node), not (node, leaf index).
 * Step 1 and step 2 use node (7,1): sites A, B, C; step 2 adds a new site X before B and C. lerp(0.5) must pair A, B, C by site and
 * leave X unpaired. A site L that runs 3 times in one node pairs its occurrences in order (1, 11, 21).
 * Prints `interp8 ok` or `interp8 bad <b>`. Exit 1 when bad > 0.
 * Build with -DINTERP8_FAULT (the old (node, idx) key and node gate): the run must fail (bad above 0). */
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

#define SITE_A 0x1001u
#define SITE_B 0x1002u
#define SITE_C 0x1003u
#define SITE_X 0x1004u
#define SITE_L 0x1005u

PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_interp_drop_keys(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }

static Mtx s1[4], s2a[4], s2b[4], s2c[4], s2x[4], l1[3], l2[3];

/* One record: site tag, dest pointer, mf[3][0] = v. */
static void rec(unsigned site, const void* d, float v) {
    float mf[4][4];
    memset(mf, 0, sizeof mf);
    mf[3][0] = v;
    pm_interp_site = site;
    pm_interp_record(mf, (void*)d);
}

static int want(const void* d, float v) {
    const float (*r)[4] = pm_interp_find(d);
    if (!r) return 1;
    return r[3][0] != v;
}

static int absent(const void* d) { return pm_interp_find(d) != 0; }

int main(void) {
    int bad = 0;
    /* step 1: node (7,1), sites A, B, C with values 0, 10, 20 */
    pm_interp_start();
    pm_interp_open(7, 1);
    rec(SITE_A, &s1[0], 0.f);
    rec(SITE_B, &s1[1], 10.f);
    rec(SITE_C, &s1[2], 20.f);
    pm_interp_close();
    pm_interp_stop();
    /* step 2: node (7,1), A 2, new X 99, B 12, C 22 */
    pm_interp_start();
    pm_interp_open(7, 1);
    rec(SITE_A, &s2a[0], 2.f);
    rec(SITE_X, &s2x[0], 99.f);
    rec(SITE_B, &s2b[0], 12.f);
    rec(SITE_C, &s2c[0], 22.f);
    pm_interp_close();
    pm_interp_lerp(0.5f);
    bad += want(&s2a[0], 1.f);
    bad += want(&s2b[0], 11.f);
    bad += want(&s2c[0], 21.f);
    bad += absent(&s2x[0]);
    pm_interp_stop();
    /* loop case: node (9,2), site L 3 times per step, values 0, 10, 20 then 2, 12, 22 */
    pm_interp_start();
    pm_interp_open(9, 2);
    rec(SITE_L, &l1[0], 0.f);
    rec(SITE_L, &l1[1], 10.f);
    rec(SITE_L, &l1[2], 20.f);
    pm_interp_close();
    pm_interp_stop();
    pm_interp_start();
    pm_interp_open(9, 2);
    rec(SITE_L, &l2[0], 2.f);
    rec(SITE_L, &l2[1], 12.f);
    rec(SITE_L, &l2[2], 22.f);
    pm_interp_close();
    pm_interp_lerp(0.5f);
    bad += want(&l2[0], 1.f);
    bad += want(&l2[1], 11.f);
    bad += want(&l2[2], 21.f);
    pm_interp_stop();
    printf(bad ? "interp8 bad %d\n" : "interp8 ok\n", bad);
    return bad != 0;
}
