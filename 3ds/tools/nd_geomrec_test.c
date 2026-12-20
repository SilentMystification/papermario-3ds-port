/* nd_geomrec_test.c: ORDER2 host test. pm_gbi_gv_at (nd_geom.c) must give the same NdGvP for a record whatever the walker globals hold.
 * The walker globals (lt, lt_n, lk, cur_plan, comb_mode5, plan_active, vp_sx..vp_ty, nd_bo) are defined here. The test sets them to
 * poison set 0, runs pm_gbi_gv_at on 64 random NdGvC records, sets poison set 1, runs the same records again. Each output must be
 * bit equal (memcmp). A read of a walker global in pm_gbi_gv_at makes the two runs differ.
 * The test links nd_geom.c with --unresolved-symbols=ignore-all: only pm_gbi_gv_at and nd_gv_params (nd_model.c) run here.
 * Seeded fault (order2.sh builds a copy of nd_geom.c with one read back on cur_plan.vtx): the test must FAIL.
 * Prints `geomrec ok 64 records 2 poisons` and exit 0, or FAIL lines and exit 1. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "nd.h"
#include "nd_int.h"
#include "pm_gpu.h"

#define ND_NREC 64

/* the walker globals of nd_geom.c, defined for the link. Only the poison sets write them. */
NdLight lt[9];
unsigned lt_n;
s8 lk[2][3];
PmPlan cur_plan;
int comb_mode5, plan_active;
float vp_sx, vp_sy, vp_tx, vp_ty;
NdBo nd_bo;

/* stand-ins for the pure helpers pm_gbi_gv_at calls (nd_tex_set.c unpack8, nd_comb.c nd_cw_ashade): the same bodies, kept here so the link stays small */
float pm_f255[256];
void unpack8(unsigned c, float o[4]) { o[0] = pm_f255[(c >> 24) & 255u]; o[1] = pm_f255[(c >> 16) & 255u]; o[2] = pm_f255[(c >> 8) & 255u]; o[3] = pm_f255[c & 255u]; }
int nd_cw_ashade(uint32_t w0, uint32_t w1) { return !w0 || ((w0 >> 12) & 7) == 4 || ((w0 >> 9) & 7) == 4 || ((w1 >> 12) & 7) == 4 || ((w1 >> 9) & 7) == 4; }

/* the stand-in of the GPU fog factor (pm_gpu.c): fixed values, so the fog switch path is the same in both runs */
int pm_gpu_gv_zcoef(float* a, float* b) { if (a) *a = 1.5f; if (b) *b = 0.25f; return 1; }

static uint32_t rs = 0x0C0FFEE5u;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static float frnd(void) { return (float)(rnd() & 0xffffu) / 65536.f; }

static NdGvC rec[ND_NREC];
static NdLight rec_lt[ND_NREC][9];
static int8_t rec_lk[ND_NREC][2][3];
static uint32_t rec_geo[ND_NREC], rec_tss[ND_NREC];
static int rec_tw[ND_NREC], rec_th[ND_NREC];
static NdGvP ref[ND_NREC], cur[ND_NREC];

static void poison(int k) {
    int i, q, r, c;
    for (i = 0; i < 9; i++) for (q = 0; q < 3; q++) { lt[i].col[q] = (uint8_t)(k ? 0xa5u + 7u * i + q : 0x13u + 3u * i + 5u * q); lt[i].dir[q] = (int8_t)(k ? -9 - i - q : 11 + i + q); }
    lt_n = k ? 3u : 5u;
    for (r = 0; r < 2; r++) for (c = 0; c < 3; c++) lk[r][c] = (s8)(k ? -17 + 4 * r + c : 21 - 3 * r + c);
    cur_plan.vtx = k ? 0x0102a0f0u : 0xc0b0a090u; cur_plan.vtxname = (unsigned char)(k ? 3 : 9);
    comb_mode5 = k; plan_active = !k;
    vp_sx = k ? 96.f : 160.f; vp_sy = k ? 72.f : 120.f; vp_tx = k ? 1.5f : 0.25f; vp_ty = k ? -2.f : 3.f;
    nd_bo.x0 = k ? 7 : 40; nd_bo.y0 = k ? 9 : 2; nd_bo.fx = k ? 0.75f : 0.125f; nd_bo.fy = k ? 0.5f : 0.875f; nd_bo.cur = k;
}

static void mkrec(int n) {
    static const int sz[6] = { 1, 2, 4, 8, 32, 64 };
    NdGvC* g = &rec[n];
    int q, i;
    memset(g, 0, sizeof *g);
    g->w0 = rnd(); g->w1 = rnd(); g->env = rnd(); g->oml = rnd(); g->primz = rnd();
    g->use_t1 = rnd() & 1; g->dual_on = rnd() & 1; g->fogf = rnd(); g->tex_on = rnd() & 1; g->fogmix = rnd() & 1;
    g->comb5 = rnd() & 1; g->plan_active = rnd() & 1; g->plan_vtx = rnd(); g->plan_vtxname = (unsigned char)(rnd() % 40u);
    for (q = 0; q < 4; q++) g->vp[q] = frnd() * 2.f + 0.5f;
    g->tile_x0 = (int)(rnd() % 64u); g->tile_y0 = (int)(rnd() % 64u); g->tile_fx = frnd(); g->tile_fy = frnd();
    g->shs = (int)(rnd() & 3u); g->sht = (int)(rnd() & 3u);
    for (i = 0; i < 9; i++) for (q = 0; q < 3; q++) { rec_lt[n][i].col[q] = (uint8_t)rnd(); rec_lt[n][i].dir[q] = (int8_t)rnd(); }
    for (i = 0; i < 2; i++) for (q = 0; q < 3; q++) rec_lk[n][i][q] = (int8_t)rnd();
    g->lt = rec_lt[n]; g->lt_n = (unsigned)(rnd() % 8u); g->lk = (const int8_t (*)[3])rec_lk[n];
    rec_geo[n] = rnd(); rec_tss[n] = rnd();
    rec_tw[n] = sz[rnd() % 6u]; rec_th[n] = sz[rnd() % 6u];
}

static void run(NdGvP* out) {
    int n;
    for (n = 0; n < ND_NREC; n++) {
        memset(&out[n], 0, sizeof out[n]);
        pm_gbi_gv_at((unsigned)rec_tss[n], rec_geo[n], rec_tw[n], rec_th[n], &out[n], &rec[n]);
    }
}

int main(void) {
    int n, bad = 0, q;
    for (q = 0; q < 256; q++) pm_f255[q] = (float)q / 255.f;
    for (n = 0; n < ND_NREC; n++) mkrec(n);
    poison(0);
    run(ref);
    poison(1);
    run(cur);
    for (n = 0; n < ND_NREC; n++) {
        if (memcmp(&cur[n], &ref[n], sizeof ref[n]) != 0) {
            bad++;
            if (bad <= 5) printf("FAIL record %d reads a walker global\n", n);
        }
    }
    if (bad) { printf("geomrec FAIL %d\n", bad); return 1; }
    printf("geomrec ok 64 records 2 poisons\n");
    return 0;
}
