/* nd_order_test.c: ORDER1 host test. nd_gv_params (nd_model.c) must give the same NdGvP for each draw in every draw order.
 * The draws are random NdGvIn records (fixed seed, the same style as nd_gv_test.c). The reference is the identity order. Then 200
 * shuffled orders (Fisher-Yates, fixed seed) replay all draws; each draw's output must be bit equal to the reference (memcmp).
 * Covered record values: tss, lighting and the light table lt / lt_n / lk (record fields here), texgen, fog, comb5, plan_active,
 * plan_vtx_ok, alpha_shade, boost (dblend), primz / prim_z, en / vc, tw / th, shs / sht, tex_on, vp, tile_x0 / tile_y0 / tile_fx /
 * tile_fy, fogmix (mix kind 2 switch), zc_ok, za / zb, fog_fm / fog_fo.
 * Not covered: pm_gbi_gv_at (nd_geom.c) fills these NdGvIn fields from walker globals (lt, lt_n, nd_bo, cur_plan, comb_mode5,
 * plan_active, vp_sx, gc->fogmix). Its reads are not reached by this test (it needs the walker link).
 * Prints `order ok 200 ...` and exit 0, or FAIL lines and exit 1.
 *
 * GVIN1 corpus modes (the real records of the game, switch gvin, nd_geom.c gvin_dump):
 *   nd_order_test --emit <file>     writes the 48 synthetic records as a gvin dump (3ds/tests/corpus/order1_sample.gvin).
 *   nd_order_test --corpus <file>   reads a gvin dump, checks the sizeof header, runs the same 200 shuffled orders on its records.
 *                                   Prints `order ok 200 corpus <n>` and exit 0. Built with -DND_ORDER_SEED: a record field is changed
 *                                   after the reference pass; the run must print FAIL and exit 1.
 * Line format (one line per chunk of up to 120 hex digits): `gvin hdr sizeof S lt 6 lk 6` once, then `gvin f<F> c<C> <K>/<N> <hex>`.
 * A call's bytes are NdGvIn (S bytes), lt_n NdLight entries (6 bytes each), lk (6 bytes). The pointer words of NdGvIn are replaced here. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "nd.h"

#define ND_NDRAW 48
#define ND_NORD 200
#define ND_CMAX 4096
#define ND_RB 1024
#define ND_CHUNK 120

_Static_assert(sizeof(NdGvIn) + 8 * 6 + 6 <= ND_RB / 2, "gvin record buffer too small");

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

/* ---- GVIN1 corpus: write and read the gvin dump ---- */

static void put_rec(FILE* fp, unsigned f, unsigned c, const Draw* d) {
    static uint8_t b[ND_RB];
    static char hx[ND_RB + 1];
    static const char dg[] = "0123456789abcdef";
    unsigned nb, p = (unsigned)sizeof d->in, i, k, nl, len;
    memcpy(b, &d->in, sizeof d->in);
    for (i = 0; i < d->in.lt_n; i++) { memcpy(b + p, &d->lt[i], 6); p += 6; }
    memcpy(b + p, d->lk, 6); p += 6;
    nb = p;
    for (i = 0; i < nb; i++) { hx[2 * i] = dg[b[i] >> 4]; hx[2 * i + 1] = dg[b[i] & 15]; }
    hx[2 * nb] = 0;
    nl = (2 * nb + ND_CHUNK - 1) / ND_CHUNK;
    for (k = 0; k < nl; k++) {
        len = 2 * nb - k * ND_CHUNK; if (len > ND_CHUNK) len = ND_CHUNK;
        fprintf(fp, "gvin f%u c%u %u/%u %.*s\n", f, c, k + 1, nl, (int)len, hx + k * ND_CHUNK);
    }
}

/* path "-": the dump goes to stdout (the caller redirects it) */
static int emit(const char* path) {
    FILE* fp = strcmp(path, "-") == 0 ? stdout : fopen(path, "w");
    int i;
    if (!fp) { printf("FAIL open %s\n", path); return 1; }
    fprintf(fp, "gvin hdr sizeof %u lt 6 lk 6\n", (unsigned)sizeof(NdGvIn));
    for (i = 0; i < ND_NDRAW; i++) {
        Draw d;
        mkdraw(&d);
        put_rec(fp, (unsigned)(i / 8), (unsigned)(i % 8) + 1u, &d);
    }
    if (fp != stdout) fclose(fp);
    return 0;
}

static int hexv(int ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    return -1;
}

static Draw cdr[ND_CMAX];
static int cn;
static int cord[ND_CMAX];
static NdGvP cref[ND_CMAX], ccur[ND_CMAX];

/* Reads the dump into cdr. Returns 0 on success, 1 after a FAIL line. */
static int load(const char* path) {
    FILE* fp = fopen(path, "r");
    char line[2048];
    static uint8_t rb[ND_RB];
    int have_hdr = 0, open = 0;
    unsigned cur_f = 0, cur_c = 0, rp = 0;
    if (!fp) { printf("FAIL open %s\n", path); return 1; }
    while (fgets(line, sizeof line, fp)) {
        unsigned f, c, k, n, s, lt, lk; int off = 0;
        const char* h;
        if (strncmp(line, "gvin hdr ", 9) == 0) {
            if (sscanf(line, "gvin hdr sizeof %u lt %u lk %u", &s, &lt, &lk) != 3 || s != sizeof(NdGvIn) || lt != sizeof(NdLight) || lk != 6u) {
                printf("FAIL header %s", line); fclose(fp); return 1;
            }
            have_hdr = 1; continue;
        }
        if (strncmp(line, "gvin f", 6) != 0) continue;
        if (!have_hdr) { printf("FAIL no header before records\n"); fclose(fp); return 1; }
        if (sscanf(line, "gvin f%u c%u %u/%u %n", &f, &c, &k, &n, &off) != 4 || off == 0) { printf("FAIL line %s", line); fclose(fp); return 1; }
        if (k == 1) {
            if (open) { printf("FAIL record f%u c%u incomplete\n", cur_f, cur_c); fclose(fp); return 1; }
            open = 1; cur_f = f; cur_c = c; rp = 0;
        } else if (!open || f != cur_f || c != cur_c) { printf("FAIL chunk order f%u c%u %u/%u\n", f, c, k, n); fclose(fp); return 1; }
        for (h = line + off; h[0] && h[1] && hexv(h[0]) >= 0 && hexv(h[1]) >= 0; h += 2) {
            if (rp >= ND_RB) { printf("FAIL record too long f%u c%u\n", f, c); fclose(fp); return 1; }
            rb[rp++] = (uint8_t)(hexv(h[0]) * 16 + hexv(h[1]));
        }
        if (k == n) {
            unsigned nl;
            if (cn >= ND_CMAX) { printf("FAIL too many records\n"); fclose(fp); return 1; }
            if (rp < sizeof(NdGvIn) + 6) { printf("FAIL short record f%u c%u\n", cur_f, cur_c); fclose(fp); return 1; }
            memcpy(&cdr[cn].in, rb, sizeof(NdGvIn));
            nl = cdr[cn].in.lt_n;
            if (nl > 8u || rp != sizeof(NdGvIn) + nl * 6u + 6u) { printf("FAIL record size f%u c%u bytes %u lt_n %u\n", cur_f, cur_c, rp, nl); fclose(fp); return 1; }
            memcpy(cdr[cn].lt, rb + sizeof(NdGvIn), nl * 6u);
            memcpy(cdr[cn].lk, rb + sizeof(NdGvIn) + nl * 6u, 6);
            cdr[cn].in.lt = cdr[cn].lt; cdr[cn].in.lt_n = nl; cdr[cn].in.lk = cdr[cn].lk;
            cn++; open = 0;
        }
    }
    fclose(fp);
    if (!have_hdr) { printf("FAIL no header\n"); return 1; }
    if (open) { printf("FAIL record f%u c%u incomplete at end\n", cur_f, cur_c); return 1; }
    if (cn == 0) { printf("FAIL no records\n"); return 1; }
    return 0;
}

static void crun(NdGvP* out) {
    int k;
    for (k = 0; k < cn; k++) {
        int d = cord[k];
        memset(&out[d], 0, sizeof out[d]);
        nd_gv_params(&cdr[d].in, &out[d]);
    }
}

static int corpus_main(const char* path) {
    int i, o, bad = 0;
    if (load(path)) return 1;
    for (i = 0; i < cn; i++) cord[i] = i;
    crun(cref);
    for (o = 0; o < ND_NORD; o++) {
        for (i = cn - 1; i > 0; i--) { int j = (int)(rnd() % (uint32_t)(i + 1)); int t = cord[i]; cord[i] = cord[j]; cord[j] = t; }
#ifdef ND_ORDER_SEED
        if (o == 1) cdr[0].in.tss ^= 0x10000u; /* seeded fault: a record field changes between the reference and the shuffled orders */
#endif
        crun(ccur);
        for (i = 0; i < cn; i++) {
            if (memcmp(&ccur[i], &cref[i], sizeof cref[i]) != 0) {
                bad++;
                if (bad <= 5) printf("FAIL order %d draw %d\n", o, i);
            }
        }
    }
    if (bad) { printf("order FAIL %d\n", bad); return 1; }
    printf("order ok %d corpus %d records\n", ND_NORD, cn);
    return 0;
}

int main(int argc, char** argv) {
    int i, o, bad = 0, nfx = 0, nboost = 0;
    if (argc == 3 && strcmp(argv[1], "--emit") == 0) return emit(argv[2]);
    if (argc == 3 && strcmp(argv[1], "--corpus") == 0) return corpus_main(argv[2]);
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
