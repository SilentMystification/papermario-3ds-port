/* FLKRX: a leaf pairs with the previous step only when its (node, call site) has the same occurrence count in both steps.
 * The occurrence index alone (INTERP8 key) pairs the k-th draw of a site with the k-th draw of the step before. When a draw of
 * the site dies or spawns (a fire particle, a battle HUD element) the later occurrences shift: each one lerps from another
 * object's matrix (a flicker or a flight across the screen). The count guard leaves the whole site unpaired for that step.
 * Steps: site L (loop) and site A (steady) in node (9,3) and (9,4).
 *   case 1: L 0, 10, 20 then L 2, 22 (the middle draw died): no L leaf paired, A pairs (0 to 2 at t 0.5 = 1).
 *   case 2: L 0, 10 then L 2, 12, 22 (a draw spawned): no L leaf paired.
 *   case 3: L 0, 10, 20 then L 2, 12, 22 (count kept): every L leaf paired (1, 11, 21).
 * Prints `interp_cnt ok` or `interp_cnt bad <b>`. Exit 1 when bad > 0. */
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
#define SITE_L 0x1005u

PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_interp_drop_keys(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }

static Mtx a1[1], a2[1], l1[3], l2[3], l3[3], m1[2], m2[3];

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

static int paired(const void* d) { return pm_interp_find(d) != 0; }

int main(void) {
    int bad = 0;
    /* case 1: node (9,3). step 1: L 0, 10, 20; A 0. step 2: L 2, 22 (middle died); A 2 */
    pm_interp_start();
    pm_interp_open(9, 3);
    rec(SITE_L, &l1[0], 0.f);
    rec(SITE_L, &l1[1], 10.f);
    rec(SITE_L, &l1[2], 20.f);
    rec(SITE_A, &a1[0], 0.f);
    pm_interp_close();
    pm_interp_stop();
    pm_interp_start();
    pm_interp_open(9, 3);
    rec(SITE_L, &l2[0], 2.f);
    rec(SITE_L, &l2[1], 22.f);
    rec(SITE_A, &a2[0], 2.f);
    pm_interp_close();
    pm_interp_lerp(0.5f);
    bad += paired(&l2[0]);
    bad += paired(&l2[1]);
    bad += want(&a2[0], 1.f);
    pm_interp_stop();

    /* case 2: node (9,4). step 1: L 0, 10. step 2: L 2, 12, 22 (a draw spawned) */
    pm_interp_start();
    pm_interp_open(9, 4);
    rec(SITE_L, &m1[0], 0.f);
    rec(SITE_L, &m1[1], 10.f);
    pm_interp_close();
    pm_interp_stop();
    pm_interp_start();
    pm_interp_open(9, 4);
    rec(SITE_L, &m2[0], 2.f);
    rec(SITE_L, &m2[1], 12.f);
    rec(SITE_L, &m2[2], 22.f);
    pm_interp_close();
    pm_interp_lerp(0.5f);
    bad += paired(&m2[0]);
    bad += paired(&m2[1]);
    bad += paired(&m2[2]);
    pm_interp_stop();

    /* case 3: node (9,5), count kept at 3: every L leaf pairs */
    pm_interp_start();
    pm_interp_open(9, 5);
    rec(SITE_L, &l3[0], 0.f);
    rec(SITE_L, &l3[1], 10.f);
    rec(SITE_L, &l3[2], 20.f);
    pm_interp_close();
    pm_interp_stop();
    pm_interp_start();
    pm_interp_open(9, 5);
    rec(SITE_L, &l2[0], 2.f);
    rec(SITE_L, &l2[1], 12.f);
    rec(SITE_L, &l2[2], 22.f);
    pm_interp_close();
    pm_interp_lerp(0.5f);
    bad += want(&l2[0], 1.f);
    bad += want(&l2[1], 11.f);
    bad += want(&l2[2], 21.f);
    pm_interp_stop();

    printf(bad ? "interp_cnt bad %d\n" : "interp_cnt ok\n", bad);
    return bad != 0;
}
