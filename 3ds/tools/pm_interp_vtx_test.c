/* INTERP2: the vertex pair table of pm_interp.c. prev ob 0 and cur ob 100 at t 0.5 give 50; a load larger than the slot or a step with no
 * pm_interp_vtx gives the input pointer. Prints `interp2 ok` or `interp2 bad <b>`. --fault: the expected value is 100 (cur), bad must be above 0. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ultra64.h"
#include "pm_port.h"

void pm_interp_start(void);
void pm_interp_stop(void);
void pm_interp_lerp(float t);
unsigned pm_interp_drops(void); /* INTERP7 */
void pm_interp_drop_keys(void) { }
PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }

int main(int argc, char** argv) {
    const int fault = argc > 1 && !strcmp(argv[1], "--fault");
    static Vtx cur[8], prev[8];
    int bad = 0;
    for (int i = 0; i < 8; i++) {
        cur[i].v.ob[0] = 100; cur[i].v.ob[1] = (s16)(-100 * i); cur[i].v.ob[2] = 7; cur[i].v.tc[0] = (s16)(i + 1); cur[i].v.cn[0] = 9;
        prev[i].v.ob[0] = 0; prev[i].v.ob[1] = 0; prev[i].v.ob[2] = 7; prev[i].v.tc[0] = 55;
    }
    pm_interp_start();
    /* no pm_interp_vtx this step */
    pm_interp_lerp(0.5f);
    if (pm_interp_vfind(cur, 8) != cur) bad++;
    pm_interp_stop();
    pm_interp_start();
    pm_interp_vtx(cur, prev, 8);
    if (pm_interp_vfind(cur, 8) != cur) bad++; /* not lerped yet */
    pm_interp_lerp(0.5f);
    const Vtx* r = (const Vtx*)pm_interp_vfind(cur, 8);
    if (r == cur) bad++;
    else {
        const s16 want = fault ? 100 : 50;
        if (r[0].v.ob[0] != want) bad++;
        if (r[2].v.ob[1] != -100) bad++; /* (0 + (-200 - 0) * 0.5) */
        if (r[3].v.tc[0] != 4 || r[3].v.cn[0] != 9) bad++; /* tc and cn from cur */
    }
    const Vtx* s = (const Vtx*)pm_interp_vfind(cur + 2, 3); /* inside the slot: the copy at the same offset */
    if (s != r + 2) bad++;
    if (pm_interp_vfind(cur, 9) != cur) bad++; /* n differs */
    if (pm_interp_vfind(cur + 4, 5) != cur + 4) bad++; /* runs past the slot */
    if (pm_interp_vfind(prev, 8) != prev) bad++; /* other buffer */
    /* INTERP7 case R: a new base is recorded, not lerped yet. The walk still gets the lerp of the old base (walker table, no race). */
    static Vtx nxt[8];
    memcpy(nxt, cur, sizeof nxt); nxt[0].v.ob[0] = 1;
    pm_interp_stop();
    pm_interp_start();
    pm_interp_vtx(nxt, prev, 8);
    if (pm_interp_vfind(cur, 8) != r) bad++;
    pm_interp_stop();
    /* INTERP7 case W: a 25-vertex slot (the wavy mesh), prev ob 0, cur ob 10, t 0.5 gives 5 */
    static Vtx wc[25], wp[25];
    for (int i = 0; i < 25; i++) { wc[i].v.ob[0] = 10; wp[i].v.ob[0] = 0; wc[i].v.ob[1] = 0; wp[i].v.ob[1] = 0; wc[i].v.ob[2] = 0; wp[i].v.ob[2] = 0; }
    pm_interp_start();
    pm_interp_vtx(wc, wp, 25);
    pm_interp_lerp(0.5f);
    const Vtx* rw = (const Vtx*)pm_interp_vfind(wc, 25);
    if (rw == wc || rw[24].v.ob[0] != 5) bad++;
    pm_interp_stop();
    /* INTERP7 case D: 4 slots fit, a 5th vtx of one step is dropped and counted */
    const unsigned d0 = pm_interp_drops();
    pm_interp_start();
    for (int k = 0; k < 5; k++) pm_interp_vtx(cur, prev, 8);
    if (pm_interp_drops() - d0 != 1) bad++;
    pm_interp_stop();
    printf(bad ? "interp2 bad %d\n" : "interp2 ok\n", bad);
    return bad != 0;
}
