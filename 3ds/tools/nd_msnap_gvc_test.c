/* nd_msnap_gvc_test.c: ORDER3 host test. nd_msnap_gvc (nd_msnap.c) takes its inputs from the model record only. The walker globals
 * (plan, lights, viewport) are set to two poison sets; 64 random records (nd_msnap_take from an NdDs, then nd_msnap_use) must give
 * bit equal NdGvC (memcmp) in both. nd_bo is the listed exception (handback item 1) and is held equal in both sets.
 * Prints `recleak gvc ok 64 records 2 poisons` and exit 0, or FAIL lines and exit 1. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "nd_int.h"
#include "nd_ds.h"
#include "nd_msnap.h"
#include "nd_msnapw.h"

unsigned pm_dbg_gen;
unsigned pm_frame_n;
int pm_debug_has(const char* word) { (void)word; return 0; }
void pm_log_evt(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }
int nd_cw_t1only(uint32_t w0, uint32_t w1) { return (int)((w0 ^ w1) & 1u); }
/* the walker globals nd_msnap_gvc must not read (only nd_bo, held equal) */
int plan_active, comb_mode5; PmPlan cur_plan; NdLight lt[9]; unsigned lt_n; int8_t lk[2][3]; float vp_sx, vp_sy, vp_tx, vp_ty; NdBo nd_bo;

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL %s\n", msg); fails++; } } while (0)
static uint32_t rs = 12345u;
static uint32_t rnd(void) { rs = rs * 1103515245u + 12345u; return rs >> 8; }
static float frnd(void) { return (float)(rnd() % 1000u) / 7.f; }

static uint64_t buf[(16u + sizeof(NdMSnap)) / 8u + 8u];

static void poison(int set) {
    unsigned i;
    uint32_t sv = set ? 999u : 1u;
    for (i = 0; i < 9; i++) { lt[i].col[0] = (uint8_t)(sv + i); lt[i].col[1] = 7; lt[i].col[2] = 9; lt[i].dir[0] = (int8_t)(i + sv); lt[i].dir[1] = 3; lt[i].dir[2] = 5; }
    lt_n = 3u + sv; memset(lk, (int)(sv & 0x7f), sizeof lk);
    vp_sx = 10.f + (float)sv; vp_sy = 20.f + (float)sv; vp_tx = 30.f + (float)sv; vp_ty = 40.f + (float)sv;
    plan_active = (int)(sv & 1u); comb_mode5 = (int)((sv >> 1) & 1u); cur_plan.vtx = sv * 3u; cur_plan.vtxname = (unsigned char)(sv + 5u); cur_plan.uses_tex1 = (unsigned char)(sv & 1u);
}

int main(void) {
    int k, p;
    memset(&nd_bo, 0, sizeof nd_bo); nd_bo.x0 = 3; nd_bo.y0 = 4; nd_bo.fx = 0.5f; nd_bo.fy = 0.25f; /* held equal: handback item 1 */
    CHECK(sizeof(NdMSnap) % 8u == 0u, "size is 8 bytes units");
    for (k = 0; k < 64; k++) {
        NdDs ds; NdMSnap* m = (NdMSnap*)((uint32_t*)buf + 4); const uint32_t* q = (const uint32_t*)buf + 2;
        NdGvC out[2]; unsigned i; int st;
        memset(&ds, 0, sizeof ds);
        ds.w.comb_w0 = rnd(); ds.w.comb_w1 = rnd(); ds.w.envc = rnd(); ds.w.prim = rnd(); ds.w.geom = rnd(); ds.w.omode_l = rnd(); ds.w.omode_h = rnd();
        ds.w.tst1.tile_shift[0][0] = rnd() & 3u; ds.w.tst1.tile_shift[0][1] = rnd() & 3u; ds.w.tst1.tile_shift[1][0] = rnd() & 3u; ds.w.tst1.tile_shift[1][1] = rnd() & 3u;
        ds.dual_on = (int)(rnd() & 1u); ds.fogc = rnd(); ds.blendc = rnd(); ds.fog_fm = (int)(rnd() & 3u); ds.fog_fo = (int)(rnd() & 3u);
        ds.lt_n = rnd() % 8u; for (i = 0; i < 9; i++) { ds.lt[i].col[0] = (uint8_t)rnd(); ds.lt[i].dir[0] = (int8_t)rnd(); }
        for (i = 0; i < 2; i++) for (st = 0; st < 3; st++) ds.lk[i][st] = (int8_t)rnd();
        ds.vp_sx = frnd(); ds.vp_sy = frnd(); ds.vp_tx = frnd(); ds.vp_ty = frnd();
        ((uint32_t*)buf)[0] = 1u; /* header: bit 0 set, index 0: the snap at q + 2 */
        nd_msnap_take(&ds, m);
        m->d_mode5 = rnd() & 1u; m->d_plan = rnd() & 1u; m->d_vtx = rnd(); m->d_vtxname = rnd() % 40u; m->d_t1 = rnd() & 1u;
        m->d_primz = rnd() & 1u; m->d_fogf = rnd(); m->d_texon = rnd() & 1u;
        nd_msnap_use(q);
        for (p = 0; p < 2; p++) {
            poison(p);
            memset(&out[p], 0, sizeof out[p]);
            nd_msnap_gvc(&out[p]);
        }
        CHECK(memcmp(&out[0], &out[1], sizeof out[0]) == 0, "gvc output equal under both poison sets");
        CHECK(out[0].lt == m->lt && out[0].lt_n == m->lt_n && out[0].lk == m->lk, "lights come from the record");
        CHECK(out[0].vp[0] == ds.vp_sx && out[0].vp[3] == ds.vp_ty, "viewport comes from the record");
        CHECK(out[0].comb5 == (int)m->d_mode5 && out[0].plan_vtx == m->d_vtx, "plan words come from the record");
    }
    printf("sizeof NdMSnap %u\n", (unsigned)sizeof(NdMSnap));
    if (fails) return 1;
    printf("recleak gvc ok 64 records 2 poisons\n");
    return 0;
}
