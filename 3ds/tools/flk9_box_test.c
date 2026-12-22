/* FLK9: window backgrounds. draw_box draws each window as PM_ARECT(boxKey, idx) with boxKey = the call key of its site (functions.h
 * PM_CALL_KEY). Two windows of one site and no index key pair by occurrence. Frame 1: windows A (x 0) and B (x 20). Frame 2: A leaves,
 * B at x 0, C (new) at x 20: the count stays 2, so the occurrence pairs B with A's old x. lerp(0.5) must give B x 10 (20 -> 0): the
 * unit checks B. A window with its own key (PM_DRAW_BOX_AT with an index: pause_badges.c, 16C8E0.c) gives B x 10.
 * Prints `flk9box ok` or `flk9box bad <n>`. Build with -DFLK9_BOX_SITE: every window keys by the site only (the shared key): the
 * run must fail. Without it, each window keys by its own id. */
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

#define SITE_BOX 0x4001u
#define SITE_SHARED 0x4000u

PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_interp_drop_keys(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }

static Mtx dA[1], dB[1], dC[1];
static int bad;

/* one window: its key (the own id, or the shared site key), a translate leaf x, dest d */
static void window(unsigned id, int x, Mtx* d) {
#ifdef FLK9_BOX_SITE
    (void)id;
    pm_interp_open(SITE_SHARED, 0u);
#else
    pm_interp_open(id, 0u);
#endif
    float mf[4][4];
    memset(mf, 0, sizeof mf);
    mf[0][0] = mf[1][1] = mf[2][2] = mf[3][3] = 1.f;
    mf[3][0] = (float)x;
    pm_interp_site = SITE_BOX;
    pm_interp_record(mf, d);
    pm_interp_close();
}

int main(void) {
    pm_interp_start();
    window(0x10u, 0, &dA[0]);
    window(0x20u, 20, &dB[0]);
    pm_interp_stop();

    pm_interp_start();
    window(0x20u, 0, &dB[0]);
    window(0x30u, 20, &dC[0]);
    pm_interp_lerp(0.5f);
    {
        const float (*r)[4] = pm_interp_find(&dB[0]);
        if (!r) { bad++; printf("flk9box B: no partner\n"); }
        else if (r[3][0] != 10.f) { bad++; printf("flk9box B: x %.3f want 10.000\n", r[3][0]); }
    }
    pm_interp_stop();
    printf(bad ? "flk9box bad %d\n" : "flk9box ok\n", bad);
    return bad != 0;
}
