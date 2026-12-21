/* nd_dlc_test.c: host test of nd_dlc.c (plan_native_slices S3-1, gate G1) on map shape files (big endian, loaded at SHAPE_BASE 0x80210000).
 * Every G_DL target list of the shape is compiled. For each compiled object the invariants of the old compiler must hold:
 *   - every group box equals the box of the Vtx copies of the group (the copies hold the object coordinates the box was made from)
 *   - every index lies inside the vertex range of its group, every copy has flag word 0
 *   - the vertex, triangle and geometry op counts add up, the geometry op triangle index never exceeds the group triangle count
 *   - the triangle count of a group equals a naive count: triangles whose three slots hold a vertex that the group loaded
 * The refusals are counted by reason. Usage: nd_dlc_test <shape.bin> ... */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nd.h"
#include "nd_ops.h"
#include "gbi_custom.h"
#include "nd_op.h"
#include "nd_x.h" /* IMGFX2: ND_X0, ND_X1 */
#include "nd_fs.h"

#define SHAPE_BASE 0x80210000u
static uint8_t* raw;
static size_t rawlen;
static uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static uint8_t vcopy[64 * 16];
static void ty(uint32_t (*L)[2], uint32_t (*T)[2], unsigned n) { for (unsigned i = 0; i < n; i++) { const uint32_t a = L[i][0], b = L[i][1]; T[i][0] = ND_X0(a, b); T[i][1] = ND_X1(a, b); } } /* DEL1C: raw words to units (nd_shape_conv form) */
static const void* env_vtx(uint32_t w1, unsigned n) {
    if (w1 < SHAPE_BASE || (size_t)(w1 - SHAPE_BASE) + 16u * n > rawlen) return NULL;
    const uint8_t* s = raw + (w1 - SHAPE_BASE);
    for (unsigned i = 0; i < n; i++) {
        const uint8_t* v = s + 16 * i;
        uint8_t* d = vcopy + 16 * i;
        for (int k = 0; k < 6; k++) { d[2 * k] = v[2 * k + 1]; d[2 * k + 1] = v[2 * k]; } /* ob[3], flag, tc[2]: s16 big to host */
        memcpy(d + 12, v + 12, 4);
    }
    return vcopy;
}

/* pooled objects: the vertex and index pools of the game, here plain arrays (vertex numbers start at 5000) */
static uint8_t pool_v[16u * 40000u];
static uint16_t pool_i[200000];
static unsigned pool_vn, pool_in;
static uint8_t* pool_valloc(unsigned n, unsigned* first) {
    if (pool_vn + n > 40000u) return NULL;
    *first = 5000u + pool_vn; uint8_t* p = pool_v + 16u * pool_vn; pool_vn += n; return p;
}
static uint16_t* pool_ialloc(unsigned n) {
    if (pool_in + n > 200000u) return NULL;
    uint16_t* p = pool_i + pool_in; pool_in += n; return p;
}
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; if (fails < 20) { printf("FAIL: " __VA_ARGS__); printf("\n"); } } } while (0)

static unsigned n_ok, n_ref[5], n_grp, n_tri, n_vtx;

static void check_obj(const NdObj* o, uint32_t addr, const uint32_t* l) {
    unsigned sv = 0, st = 0, sg = 0;
    for (unsigned k = 0; k < o->ngrp; k++) {
        const NdGrp* g = &o->grp[k];
        int16_t lo[3] = { 32767, 32767, 32767 }, hi[3] = { -32768, -32768, -32768 };
        for (unsigned v = 0; v < g->nvtx; v++) {
            const int16_t* s = (const int16_t*)(o->vtx + 16u * (g->vbase - o->vfirst + v));
            for (int q = 0; q < 3; q++) { if (s[q] < lo[q]) lo[q] = s[q]; if (s[q] > hi[q]) hi[q] = s[q]; }
            CHECK(s[3] == 0, "list %08x group %u: vertex flag %d", addr, k, s[3]);
        }
        CHECK(!memcmp(lo, g->lo, 6) && !memcmp(hi, g->hi, 6), "list %08x group %u: box differs from the copies", addr, k);
        for (unsigned t = 0; t < 3 * g->ntri; t++) {
            unsigned ix = o->idx[g->ibase + t];
            CHECK(ix >= g->vbase && ix < g->vbase + g->nvtx, "list %08x group %u: index %u outside %u..%u", addr, k, ix, g->vbase, g->vbase + g->nvtx);
        }
        for (unsigned q = 0; q < g->ng; q++) CHECK(o->gat[g->gbase + q] <= g->ntri, "list %08x group %u: geometry op at triangle %u of %u", addr, k, o->gat[g->gbase + q], g->ntri);
        /* naive triangle count: slots loaded by the group's own G_VTX ops */
        unsigned char live[64]; memset(live, 0, sizeof live);
        unsigned nt = 0;
        for (uint32_t j = g->op0; j < g->op1; j++) {
            uint32_t w0 = l[2 * j], w1 = l[2 * j + 1];
            if ((w0 >> 24) == ND_FS_VTX) { unsigned n = (w0 >> 12) & 0xFF, e = (w0 >> 1) & 0x7F, v0 = e >= n ? e - n : 0; for (unsigned t = 0; t < n && v0 + t < 64; t++) live[v0 + t] = 1; }
            else if ((w0 >> 24) == ND_FS_TRI1 || (w0 >> 24) == ND_FS_TRI2)
                for (int t = 0; t < ((w0 >> 24) == ND_FS_TRI2 ? 2 : 1); t++) {
                    uint32_t w = t ? w1 : w0;
                    unsigned a = ((w >> 16) & 0xFF) / 2, b = ((w >> 8) & 0xFF) / 2, c = (w & 0xFF) / 2;
                    if (a < 64 && b < 64 && c < 64 && live[a] && live[b] && live[c]) nt++;
                }
        }
        CHECK(nt == g->ntri, "list %08x group %u: %u triangles, naive count %u", addr, k, g->ntri, nt);
        sv += g->nvtx; st += g->ntri; sg += g->ng;
    }
    CHECK(sv == o->nvtx && 3 * st == o->nidx && sg == o->ngop, "list %08x: totals vertices %u/%u indices %u/%u gops %u/%u", addr, sv, o->nvtx, 3 * st, o->nidx, sg, o->ngop);
    n_grp += o->ngrp; n_tri += st; n_vtx += sv;
}

/* S6-2c-1: nd_ent_segments on hand-made lists (host order word pairs). */
static void ent_seg_test(void) {
    uint32_t L[8][2];
    uint32_t T[8][2];
    NdEntSeg seg[8];
    unsigned ns = 0;
    uint32_t bad = 0;
    int rc;
    memset(L, 0, sizeof L);
    L[0][0] = (OP_VTX << 24) | (3u << 12) | (3u << 1); /* 3 Vtx at slot 0 */
    L[1][0] = (OP_TRI1 << 24) | (0u << 16) | (2u << 8) | 4u; /* slots 0, 1, 2 */
    L[2][0] = (OP_SETCOMBINE << 24) | 0x123456u; L[2][1] = 0xABCDEF01u;
    L[3][0] = (OP_TRI1 << 24) | (0u << 16) | (2u << 8) | 4u;
    L[4][0] = OP_ENDDL << 24;
    ty(L, T, 8);
    rc = nd_ent_segments(&T[0][0], seg, 8, &ns, &bad);
    CHECK(rc == NDR_OK && ns == 2, "ent: two segments for one SETCOMBINE between (rc %d, nseg %u)", rc, ns);
    if (ns == 2) {
        CHECK(seg[0].op0 == 0 && seg[0].op1 == 2 && seg[0].sop0 == 0 && seg[0].ntri == 1 && seg[0].tri0 == 0, "ent: segment 0 range");
        CHECK(!seg[0].d.has_comb && seg[0].d.n_tex == 0, "ent: segment 0 has no delta");
        CHECK(seg[1].op0 == 3 && seg[1].op1 == 4 && seg[1].sop0 == 2 && seg[1].ntri == 1 && seg[1].tri0 == 1, "ent: segment 1 range");
        CHECK(seg[1].d.has_comb && seg[1].d.cw0 == L[2][0] && seg[1].d.cw1 == L[2][1], "ent: segment 1 combine delta");
    }
    /* GEOMETRYMODE and SETOTHERMODE_L in the delta: composed as nd_mode_compile does */
    L[2][0] = (OP_GEOMETRYMODE << 24) | 0x00FFFFFEu; L[2][1] = 0x4u;
    L[3][0] = (OP_TRI1 << 24) | (0u << 16) | (2u << 8) | 4u;
    ty(L, T, 8);
    rc = nd_ent_segments(&T[0][0], seg, 8, &ns, &bad);
    CHECK(rc == NDR_OK && ns == 2 && seg[1].d.has_geom && seg[1].d.gand == 0x00FFFFFEu && seg[1].d.gor == 0x4u, "ent: geometry delta");
    L[2][0] = (OP_SETOTHERMODE_L << 24) | (8u << 8) | 7u; L[2][1] = 0x00400000u; /* len 8 at sft 16 */
    ty(L, T, 8);
    rc = nd_ent_segments(&T[0][0], seg, 8, &ns, &bad);
    CHECK(rc == NDR_OK && seg[1].d.has_mode && seg[1].d.wl == 0x00FF0000u && seg[1].d.vl == 0x00400000u, "ent: other mode delta mask and value");
    /* a sync op is neutral: one segment */
    L[2][0] = (OP_PIPESYNC << 24); L[2][1] = 0;
    ty(L, T, 8);
    rc = nd_ent_segments(&T[0][0], seg, 8, &ns, &bad);
    CHECK(rc == NDR_OK && ns == 1 && seg[0].op1 == 4 && seg[0].ntri == 2, "ent: sync op does not cut");
    /* a DL op (not in the known set) refuses the list with its code */
    L[2][0] = (OP_DL << 24); L[2][1] = 0x80210000u;
    ty(L, T, 8);
    rc = nd_ent_segments(&T[0][0], seg, 8, &ns, &bad);
    CHECK(rc == NDR_OP && bad == ND_FS_CALL, "ent: unknown op refused with its code (rc %d bad %x)", rc, bad);
    /* a triangle on a slot the list did not load refuses */
    L[2][0] = (OP_SETCOMBINE << 24); L[2][1] = 1;
    L[3][0] = (OP_TRI1 << 24) | (10u << 16) | (2u << 8) | 4u; /* slot 5 is dead */
    ty(L, T, 8);
    rc = nd_ent_segments(&T[0][0], seg, 8, &ns, &bad);
    CHECK(rc == NDR_SLOT, "ent: triangle on a dead slot is NDR_SLOT");
    /* state ops after the last triangle: an empty tail segment keeps the exit state */
    L[3][0] = (OP_TRI1 << 24) | (0u << 16) | (2u << 8) | 4u;
    L[4][0] = (OP_SETENVCOLOR << 24); L[4][1] = 0xFF00FF00u;
    L[5][0] = OP_ENDDL << 24;
    ty(L, T, 8);
    rc = nd_ent_segments(&T[0][0], seg, 8, &ns, &bad);
    CHECK(rc == NDR_OK && ns == 3 && seg[2].ntri == 0 && seg[2].d.has_env && seg[2].d.env == 0xFF00FF00u, "ent: tail segment with the env colour");
    printf("nd_dlc ent: %s\n", fails ? "FAIL" : "PASS");
}

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "usage: nd_dlc_test <shape.bin> ...\n"); return 2; }
    /* designated: the context fields added since (ctx, vtx_c, valloc_c, ialloc_c, scr) are NULL, as before */
    NdDlcEnv env = { .vtx = env_vtx };
    NdDlcEnv envp = { .vtx = env_vtx, .valloc = pool_valloc, .ialloc = pool_ialloc };
    ent_seg_test();
    for (int a = 1; a < argc; a++) {
        FILE* f = fopen(argv[a], "rb");
        if (!f) { printf("FAIL: cannot open %s\n", argv[a]); return 1; }
        fseek(f, 0, SEEK_END); rawlen = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
        raw = malloc(rawlen);
        if (!raw || fread(raw, 1, rawlen, f) != rawlen) { printf("FAIL: read %s\n", argv[a]); return 1; }
        fclose(f);
        /* G_DL targets inside the shape (op 0xDE, w1 an in-shape address) */
        static uint32_t seen[8192];
        unsigned ns = 0;
        for (size_t w = 0; w + 8 <= rawlen; w += 8) {
            uint32_t w0 = be32(raw + w), w1 = be32(raw + w + 4);
            if ((w0 >> 24) != OP_DL || w1 < SHAPE_BASE || (size_t)(w1 - SHAPE_BASE) + 8 > rawlen || (w1 & 7)) continue;
            unsigned k; for (k = 0; k < ns; k++) if (seen[k] == w1) break;
            if (k < ns || ns >= 8192) continue;
            seen[ns++] = w1;
            /* the list words in host order, up to G_ENDDL */
            static uint32_t lw[2 * (ND_DLC_MAXOPS + 1)];
            size_t off = w1 - SHAPE_BASE; unsigned i;
            for (i = 0; i < ND_DLC_MAXOPS && off + 8 * (i + 1) <= rawlen; i++) {
                lw[2 * i] = be32(raw + off + 8 * i); lw[2 * i + 1] = be32(raw + off + 8 * i + 4);
                if ((lw[2 * i] >> 24) == OP_ENDDL) break;
            }
            if (i >= ND_DLC_MAXOPS || off + 8 * (i + 1) > rawlen) { n_ref[NDR_LONG]++; continue; }
            for (unsigned q = 0; q <= i; q++) { const uint32_t a = lw[2 * q], b = lw[2 * q + 1]; lw[2 * q] = ND_X0(a, b); lw[2 * q + 1] = ND_X1(a, b); } /* DEL1C */
            NdObj o;
            int rc = nd_dlc_compile(&o, lw, &env);
            if (rc == NDR_OK) {
                n_ok++; check_obj(&o, w1, lw);
                NdObj p;
                int rp = nd_dlc_compile(&p, lw, &envp); /* the same list into the pools: same counts, vertex numbers shifted by the pool base */
                CHECK(rp == NDR_OK && p.nvtx == o.nvtx && p.nidx == o.nidx && p.ngrp == o.ngrp && p.vfirst >= 5000u, "list %08x: pooled compile differs", w1);
                if (rp == NDR_OK) { check_obj(&p, w1, lw); for (unsigned q = 0; q < p.nidx && q < 64; q++) CHECK(p.idx[q] - p.vfirst == o.idx[q], "list %08x: pooled index %u", w1, q); }
                nd_dlc_free(&o); nd_dlc_free(&p);
            } else n_ref[rc]++;
        }
        free(raw);
    }
    printf("nd_dlc: lists compiled %u (groups %u, vertices %u, triangles %u), refused op %u slot %u vtx %u long %u\n", n_ok, n_grp, n_vtx, n_tri, n_ref[NDR_OP], n_ref[NDR_SLOT], n_ref[NDR_VTX], n_ref[NDR_LONG]);
    CHECK(n_ok > 50 && n_tri > 1000, "too few lists compiled: %u lists, %u triangles", n_ok, n_tri);
    puts(fails ? "nd_dlc: FAIL" : "nd_dlc: PASS");
    return fails != 0;
}
