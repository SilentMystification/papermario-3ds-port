/* FLK9C: msg frame quads. draw_message_window keys each quad as PM_ARECT("msg_draw_quad", key + i) with key = printer serial * 4096
 * (msg_draw.c). Printer serials are consecutive, so the old key (serial + i) let quad i of one printer share a key with quad i-1 of the
 * next printer: the occurrence then paired the two printers. Frame 1: printer 1 quad 1 at x 0, printer 2 quad 0 at x 20. Frame 2:
 * printer 1 is gone, printer 2 quad 0 at x 0. lerp(0.5) must give printer 2 x 10 (20 -> 0).
 * Prints `flk9frame ok` or `flk9frame bad <n>`. Build with -DFLK9_FRAME_OLD: the old key (serial + i) must fail. */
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

#define SITE_QUAD 0x4002u
#define QUAD_NAME 0x5151u

PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_interp_drop_keys(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }

static Mtx dP1[1], dP2[1];
static int bad;

/* one quad of printer serial: the key of msg_draw.c (serial * 4096 + quad), or the old serial + quad under FLK9_FRAME_OLD */
static void quad(unsigned serial, unsigned q, int x, Mtx* d) {
#ifdef FLK9_FRAME_OLD
    unsigned key = serial + q;
#else
    unsigned key = serial * 4096u + q;
#endif
    pm_interp_open(QUAD_NAME, key);
    float mf[4][4];
    memset(mf, 0, sizeof mf);
    mf[0][0] = mf[1][1] = mf[2][2] = mf[3][3] = 1.f;
    mf[3][0] = (float)x;
    pm_interp_site = SITE_QUAD;
    pm_interp_record(mf, d);
    pm_interp_close();
}

int main(void) {
    pm_interp_start();
    quad(1u, 1u, 0, &dP1[0]);
    quad(2u, 0u, 20, &dP2[0]);
    pm_interp_stop();

    pm_interp_start();
    quad(2u, 0u, 0, &dP2[0]);
    pm_interp_lerp(0.5f);
    {
        const float (*r)[4] = pm_interp_find(&dP2[0]);
        if (!r) { bad++; printf("flk9frame P2: no partner\n"); }
        else if (r[3][0] != 10.f) { bad++; printf("flk9frame P2: x %.3f want 10.000\n", r[3][0]); }
    }
    pm_interp_stop();
    printf(bad ? "flk9frame bad %d\n" : "flk9frame ok\n", bad);
    return bad != 0;
}
