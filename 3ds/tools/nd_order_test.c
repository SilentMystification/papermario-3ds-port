/* nd_order_test.c: ORDER1 host test. nd_gv_params (nd_model.c) must give the same NdGvP for each draw in every draw order.
 * The draws are random NdGvIn records (fixed seed, the same style as nd_gv_test.c). The reference is the identity order. Then 200
 * shuffled orders (Fisher-Yates, fixed seed) replay all draws; each draw's output must be bit equal to the reference (memcmp).
 * Covered record values: tss, lighting and the light table lt / lt_n / lk (record fields here), texgen, fog, comb5, plan_active,
 * plan_vtx_ok, alpha_shade, boost (dblend), primz / prim_z, en / vc, tw / th, shs / sht, tex_on, vp, tile_x0 / tile_y0 / tile_fx /
 * tile_fy, fogmix (mix kind 2 switch), zc_ok, za / zb, fog_fm / fog_fo.
 * Not covered: pm_gbi_gv_at (nd_geom.c) fills these NdGvIn fields from walker globals (lt, lt_n, nd_bo, cur_plan, comb_mode5,
 * plan_active, vp_sx, gc->fogmix). Its reads are not reached by this test (it needs the walker link).
 * Prints `order ok 200` and exit 0, or FAIL lines and exit 1. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "nd.h"

#define ND_NDRAW 48
#define ND_NORD 200

typedef struct { NdGvIn in; NdLight lt[8]; int8_t lk[2][3]; } Draw;

static uint32_t rs = 0x5EED1234u;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static float frnd(void) { return (float)(rnd() & 0xffffu) / 65536.f; }

static Draw dr[ND_NDRAW];
static int ord[ND_NDRAW];
static NdGvP ref[ND_NDRAW], cur[ND_NDRAW];

static void mkdraw(Draw* d) {
    static const int sz[6] = { 1, 2, 4, 8, 32, 64 };
    NdGvIn* in = &d->in;
    int q, k, r, c;
    memset(in, 0, sizeof *in);
    in->tss = rnd();
    in->lighting = rnd() & 1; in->texgen = rnd() & 1; in->fog = (rnd() & 3) != 0;
    in->comb5 = rnd() & 1; in->plan_active = rnd() & 1; in->plan_vtx_ok = rnd() & 1; in->alpha_shade = rnd() & 1;
    in->boost = rnd() & 1;
    in->primz = rnd() & 1; in->prim_z = rnd() & 0x7fffu;
    for (q = 0; q < 4; q++) { in->en[q] = frnd(); in->vc[q] = frnd(); in->vp[q] = frnd() * 2.f + 0.5f; }
    in->tw = sz[rnd() % 6]; in->th = sz[rnd() % 6];
    in->shs = rnd() & 3; in->sht = rnd() & 3;
    in->tex_on = rnd() & 1;
    in->tile_x0 = (int)(rnd() % 64); in->tile_y0 = (int)(rnd() % 64);
    in->tile_fx = frnd(); in->tile_fy = frnd();
    in->fogmix = rnd() & 1; in->zc_ok = (rnd() & 3) != 0;
    in->za = 0.5f + frnd() * 2.f; in->zb = frnd() - 0.5f;
    in->fog_fm = (int)(rnd() % 2000u) - 1000; in->fog_fo = (int)(rnd() % 2000u) - 1000;
    for (k = 0; k < 8; k++) {
        for (q = 0; q < 3; q++) { d->lt[k].col[q] = (uint8_t)rnd(); d->lt[k].dir[q] = (int8_t)rnd(); }
    }
    for (r = 0; r < 2; r++) for (c = 0; c < 3; c++) d->lk[r][c] = (int8_t)rnd();
    in->lt = d->lt; in->lt_n = 4; in->lk = d->lk;
}

static void run(NdGvP* out) {
    int k;
    for (k = 0; k < ND_NDRAW; k++) {
        int d = ord[k];
        memset(&out[d], 0, sizeof out[d]);
        nd_gv_params(&dr[d].in, &out[d]);
    }
}

int main(void) {
    int i, o, bad = 0, nfx = 0, nboost = 0;
    for (i = 0; i < ND_NDRAW; i++) { mkdraw(&dr[i]); ord[i] = i; }
    run(ref);
    for (i = 0; i < ND_NDRAW; i++) { if (ref[i].fxon) nfx++; if (ref[i].boost) nboost++; }
    for (o = 0; o < ND_NORD; o++) {
        for (i = ND_NDRAW - 1; i > 0; i--) { int j = (int)(rnd() % (uint32_t)(i + 1)); int t = ord[i]; ord[i] = ord[j]; ord[j] = t; }
        run(cur);
        for (i = 0; i < ND_NDRAW; i++) {
            if (memcmp(&cur[i], &ref[i], sizeof ref[i]) != 0) {
                bad++;
                if (bad <= 5) printf("FAIL order %d draw %d\n", o, i);
            }
        }
    }
    if (bad) { printf("order FAIL %d\n", bad); return 1; }
    printf("order ok %d orders %d draws fxon %d boost %d\n", ND_NORD, ND_NDRAW, nfx, nboost);
    return 0;
}
