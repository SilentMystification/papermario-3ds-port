/* FLK9: the item select row. The icon is a hud element anchor (node key: the element serial, leaf: its translate). The text of the
 * same row is a draw_msg node. Without a text anchor the text has no leaf and stays at the step position while the icon lerps: the
 * two split while the list scrolls. With FLK9_TEXT_ANCHOR the text is an anchor (node key: the row, leaf: the same translate kind)
 * and moves with the icon.
 * Frame 1: rows 0..2 at icon y 16 + 24 k, text y 16 + 24 k + 4. Frame 2: the list scrolls by -16 (every row -16).
 * lerp(0.5): the icon offset (lerped minus current) must equal the text offset. Prints `flk9text ok` or `flk9text bad <n>`.
 * Build without -DFLK9_TEXT_ANCHOR is the current code: it must fail (text offset 0, icon offset -8). */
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

#define SITE_ICON 0x3001u
#define SITE_TEXT 0x3002u

PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_interp_drop_keys(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }

#define ROWS 3
static Mtx dIcon[ROWS], dText[ROWS];
static int bad;

/* one record: a translate leaf (y) for dest d */
static void leaf(const void* d, int y, unsigned site) {
    float mf[4][4];
    memset(mf, 0, sizeof mf);
    mf[0][0] = mf[1][1] = mf[2][2] = mf[3][3] = 1.f;
    mf[3][1] = (float)y;
    pm_interp_site = site;
    pm_interp_record(mf, (void*)d);
}

/* one step: each row opens its icon node (element serial key) and its text node */
static void step(int scroll) {
    pm_interp_start();
    for (int k = 0; k < ROWS; k++) {
        const int iy = 16 + 24 * k + scroll, ty = 16 + 24 * k + 4 + scroll;
        pm_interp_open(0x100u + (unsigned)k, 0u);
        leaf(&dIcon[k], iy, SITE_ICON);
        pm_interp_close();
#ifdef FLK9_TEXT_ANCHOR
        pm_interp_open(0x5000u + (unsigned)k, 0u);
        leaf(&dText[k], ty, SITE_TEXT);
        pm_interp_close();
#else
        (void)ty;
#endif
    }
}

static float offset_of(const Mtx* d, int cur_y, int* found) {
    const float (*r)[4] = pm_interp_find(d);
    *found = r != 0;
    return r ? r[3][1] - (float)cur_y : 0.f;
}

int main(void) {
    step(0);
    pm_interp_stop();
    step(-16);
    pm_interp_lerp(0.5f);
    for (int k = 0; k < ROWS; k++) {
        int fi, ft;
        const float oi = offset_of(&dIcon[k], 16 + 24 * k - 16, &fi);
        const float ot = offset_of(&dText[k], 16 + 24 * k + 4 - 16, &ft);
        const float dd = oi - ot;
        if (!fi) { bad++; printf("flk9text row %d icon: no partner\n", k); }
        if (dd > 0.001f || dd < -0.001f) { bad++; printf("flk9text row %d: icon offset %.3f text offset %.3f\n", k, oi, ot); }
    }
    pm_interp_stop();
    printf(bad ? "flk9text bad %d\n" : "flk9text ok\n", bad);
    return bad != 0;
}
