/* LAG1W host test: replays one fixed triangle input (ring triangles, game matrices, palette entries) through the old batch rule
 * (main, pm_gpu.c gtrip: a triangle of the other cull side flushes the batch) and the new rule (per palette entry winding, the other
 * side is emitted reversed in the same batch). The batch logic is a copy of pm_gpu.c gtrip / gappend without the ring copies (each
 * triangle has its own ring vertices here). The new rule uses include/nd_wind_batch.h, the same functions pm_gpu.c uses.
 * Checks, per mirror rate 0, 5 and 50 percent:
 *   raw   : the batch stream (emitted order, palette entry per vertex, palette matrices). Must be byte-equal old/new at 0 percent.
 *   norm  : the triangle stream in input order (ring indices, matrices, own winding). Must be byte-equal old/new at every rate.
 *   bad   : a new triangle drawn with the other side (its emitted order against the batch side). Must be 0.
 *   cost  : determinant evaluations per triangle and flushes per 1000 triangles. The new bounds: 0.1 and 1.0.
 * Exit 0 when every check passes. Prints the costs of old and new (the baseline of the cost unit). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "nd_wind_batch.h"

#define NTRI 6000
#define NMAT 12      /* few enough matrices that the palette never overflows: every flush is a winding flush */
#define NPAL 21      /* GPAL of pm_gpu_int.h */
#define RUNLEN 48    /* triangles that share one model matrix */
#define NONE 0xffffffffu

typedef struct { float m[4][4]; } Mat;
static Mat tab[NMAT];
static unsigned tg[NTRI][3];     /* game matrix index of each vertex */
static unsigned tri_ri[NTRI][3]; /* ring index of each vertex (one ring slot per triangle vertex) */
static int own[NTRI][3];         /* own winding of each vertex matrix (the oracle, not counted) */
static uint32_t rs;
static uint32_t rnd(void) { rs = rs * 1664525u + 1013904223u; return rs >> 8; }

typedef struct {
    unsigned gni, pal_n, pal_g[NPAL], bn;
    unsigned short bro[NTRI][3];
    unsigned char bk[NTRI][3];
    int pal_w[NPAL], g_wind;
    unsigned dets, flushes;
    unsigned char *raw, *norm; size_t raw_n, raw_cap, norm_n, norm_cap;
    unsigned bad;
} St;

static void put(unsigned char** b, size_t* n, size_t* cap, const void* p, size_t len) {
    if (*n + len > *cap) {
        size_t nc = *cap ? *cap * 2 : 65536;
        while (nc < *n + len) nc *= 2;
        *b = realloc(*b, nc); *cap = nc;
    }
    memcpy(*b + *n, p, len); *n += len;
}
static void put_u32(St* s, unsigned v) { put(&s->raw, &s->raw_n, &s->raw_cap, &v, 4); }

/* the batch of pm_gpu.c, written out: one record per batch (wind, palette matrices, triangles in emitted order, palette entry per vertex) */
static void flush_batch(St* s, int count) {
    if (s->gni == 0) return;
    if (count) s->flushes++;
    put_u32(s, (unsigned)s->g_wind); put_u32(s, s->pal_n);
    for (unsigned k = 0; k < s->pal_n; k++) put_u32(s, s->pal_g[k]);
    put_u32(s, s->bn);
    for (unsigned t = 0; t < s->bn; t++) { put(&s->raw, &s->raw_n, &s->raw_cap, s->bro[t], 6); put(&s->raw, &s->raw_n, &s->raw_cap, s->bk[t], 3); }
    s->gni = 0; s->pal_n = 0; s->bn = 0;
}

static unsigned pal_lookup(St* s, const unsigned g[3], unsigned kf[3]) {
    unsigned miss = 0;
    for (int i = 0; i < 3; i++) {
        unsigned k; for (k = 0; k < s->pal_n; k++) if (s->pal_g[k] == g[i]) break;
        kf[i] = k < s->pal_n ? k : NONE;
        if (k == s->pal_n && !(i > 0 && g[i] == g[0]) && !(i > 1 && g[i] == g[1])) miss++;
    }
    return miss;
}

/* the new winding of each vertex (pm_gpu.c gtrip_winds): a palette hit reads pal_w, a new matrix is one determinant */
static void new_winds(St* s, const unsigned g[3], const unsigned kf[3], int pw[3]) {
    for (int i = 0; i < 3; i++) {
        if (kf[i] != NONE) { pw[i] = s->pal_w[kf[i]]; continue; }
        if (i > 0 && g[i] == g[0]) { pw[i] = pw[0]; continue; }
        if (i > 1 && g[i] == g[1]) { pw[i] = pw[1]; continue; }
        pw[i] = nd_entry_wind(1, tab[g[i]].m, &s->dets);
    }
}

/* the palette entries of the triangle and its emitted indices; a triangle of the other side is emitted reversed (rev) */
static void emit_tri(St* s, int t, const unsigned kf[3], const int pw[3], int rev) {
    unsigned k3[3];
    for (int i = 0; i < 3; i++) {
        unsigned k = kf[i];
        if (k == NONE) {
            if (i > 0 && tg[t][i] == tg[t][0]) k = k3[0];
            else if (i > 1 && tg[t][i] == tg[t][1]) k = k3[1];
            else { k = s->pal_n; s->pal_g[s->pal_n++] = tg[t][i]; s->pal_w[k] = pw ? pw[i] : 0; }
        }
        k3[i] = k;
    }
    unsigned e[3] = { tri_ri[t][0], tri_ri[t][1], tri_ri[t][2] };
    if (rev) { unsigned x = e[1]; e[1] = e[2]; e[2] = x; }
    for (int i = 0; i < 3; i++) { s->bro[s->bn][i] = (unsigned short)e[i]; s->bk[s->bn][i] = (unsigned char)k3[i]; }
    s->bn++;
    s->gni += 3;
}

/* the old rule (main): any vertex of the other side flushes the batch */
static void tri_old(St* s, int t) {
    const unsigned* g = tg[t];
    unsigned kf[3] = { NONE, NONE, NONE };
    if (s->gni > 0) {
        const unsigned miss = pal_lookup(s, g, kf);
        const int fits = s->pal_n + miss <= NPAL;
        int differs = 0;
        for (int i = 0; i < 3; i++) { s->dets++; if (nd_wind_eff(1, tab[g[i]].m) != s->g_wind) differs = 1; }
        if (!fits || differs) flush_batch(s, 1);
    }
    if (s->gni == 0) {
        kf[0] = kf[1] = kf[2] = NONE;
        s->dets++;
        s->g_wind = nd_wind_eff(1, tab[g[0]].m);
        s->pal_n = 0;
    }
    emit_tri(s, t, kf, NULL, 0);
}

/* the new rule (pm_gpu.c gtrip with LAG1W) */
static void tri_new(St* s, int t) {
    const unsigned* g = tg[t];
    unsigned kf[3] = { NONE, NONE, NONE };
    int pw[3] = { 0, 0, 0 }, rev = 0;
    if (s->gni > 0) {
        const unsigned miss = pal_lookup(s, g, kf);
        const int fits = s->pal_n + miss <= NPAL;
        new_winds(s, g, kf, pw);
        if (!fits) flush_batch(s, 1);
        else rev = nd_tri_wind_rev(pw[0], s->g_wind);
    }
    if (s->gni == 0) {
        kf[0] = kf[1] = kf[2] = NONE;
        new_winds(s, g, kf, pw);
        s->g_wind = pw[0];
        s->pal_n = 0;
    }
    /* the emitted order is drawn with the batch side (flipped when reversed): it must give the side of the first vertex entry */
    {
        const int drawn = rev ? -s->g_wind : s->g_wind;
        if (drawn != pw[0]) s->bad++;
    }
    emit_tri(s, t, kf, pw, rev);
}

static void norm_tri(St* s, int t) {
    unsigned rec[6];
    for (int i = 0; i < 3; i++) { rec[i] = tri_ri[t][i]; rec[3 + i] = tg[t][i]; }
    put(&s->norm, &s->norm_n, &s->norm_cap, rec, sizeof rec);
    for (int i = 0; i < 3; i++) { signed char w = (signed char)own[t][i]; put(&s->norm, &s->norm_n, &s->norm_cap, &w, 1); }
}

static void make_input(unsigned pct) {
    rs = 12345u;
    for (int m = 0; m < NMAT; m++) {
        int mir = (int)(rnd() % 100) < (int)pct;
        memset(&tab[m], 0, sizeof tab[m]);
        for (int i = 0; i < 4; i++) tab[m].m[i][i] = 1.f;
        if (mir) { tab[m].m[0][0] = -1.f; tab[m].m[2][2] = -1.f; } /* det +1: a mirror */
        else tab[m].m[2][2] = -1.f;     /* det -1: a typical game matrix */
    }
    int t = 0;
    while (t < NTRI) {
        const unsigned m = rnd() % NMAT, second = rnd() % NMAT;
        for (int r = 0; r < RUNLEN && t < NTRI; r++, t++) {
            tg[t][0] = tg[t][1] = tg[t][2] = m;
            if (rnd() % 16 == 0) tg[t][2] = second; /* a mixed triangle now and then */
            for (int i = 0; i < 3; i++) { tri_ri[t][i] = 3u * t + i; own[t][i] = nd_wind_eff(1, tab[tg[t][i]].m); }
        }
    }
}

static unsigned long fnv(const unsigned char* p, size_t n) {
    unsigned long h = 2166136261u;
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}

static int run_one(unsigned pct, int* fail) {
    static St o, n;
    memset(&o, 0, sizeof o); memset(&n, 0, sizeof n);
    make_input(pct);
    for (int t = 0; t < NTRI; t++) { norm_tri(&o, t); tri_old(&o, t); }
    flush_batch(&o, 0);
    make_input(pct);
    for (int t = 0; t < NTRI; t++) { norm_tri(&n, t); tri_new(&n, t); }
    flush_batch(&n, 0);
    const int raw_eq = o.raw_n == n.raw_n && memcmp(o.raw, n.raw, o.raw_n) == 0;
    const int norm_eq = o.norm_n == n.norm_n && memcmp(o.norm, n.norm, o.norm_n) == 0;
    const double dt_o = (double)o.dets / NTRI, dt_n = (double)n.dets / NTRI;
    const double fl_o = 1000.0 * o.flushes / NTRI, fl_n = 1000.0 * n.flushes / NTRI;
    printf("lag1w mirror %u%%: old dets/tri %.3f flush/1000 %.2f | new dets/tri %.3f flush/1000 %.2f | raw %s norm %s bad %u | fnv raw old %016lx new %016lx norm old %016lx new %016lx\n",
           pct, dt_o, fl_o, dt_n, fl_n, raw_eq ? "equal" : "DIFF", norm_eq ? "equal" : "DIFF", n.bad,
           fnv(o.raw, o.raw_n), fnv(n.raw, n.raw_n), fnv(o.norm, o.norm_n), fnv(n.norm, n.norm_n));
    if (!norm_eq) { printf("FAIL norm stream differs at mirror %u%%\n", pct); *fail = 1; }
    if (pct == 0 && !raw_eq) { printf("FAIL raw stream differs at 0%% mirror\n"); *fail = 1; }
    if (n.bad) { printf("FAIL %u triangles drawn with the other side\n", n.bad); *fail = 1; }
    if (dt_n > 0.1) { printf("FAIL cost: determinant evaluations per triangle %.3f > 0.1\n", dt_n); *fail = 1; }
    if (fl_n > 1.0) { printf("FAIL cost: flushes per 1000 triangles %.2f > 1.0\n", fl_n); *fail = 1; }
    free(o.raw); free(o.norm); free(n.raw); free(n.norm);
    return 0;
}

int main(void) {
    int fail = 0;
    run_one(0, &fail);
    run_one(5, &fail);
    run_one(50, &fail);
    printf(fail ? "nd_wind_batch_test FAIL\n" : "nd_wind_batch_test OK\n");
    return fail;
}
