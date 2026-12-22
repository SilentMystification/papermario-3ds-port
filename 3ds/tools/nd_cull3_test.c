/* nd_cull3_test.c: CULL3 table. The group box test (nd_cullbox.h, nd_box_out, the eps rule) against a sampled visibility of the
 * same box. A false reject is a box that the test removes (nd_box_out = 1) while a sample point of the box lies inside the full
 * clip volume (-w <= x, y, z <= w, w > 0, the near plane included). A linear plane test on the 8 corners cannot remove a visible
 * point, so the count must be 0. Prints the table per camera distance and object, and the camera-inside and near-straddle cases.
 * Row-vector products (p = v x M), as guMtxCatF. No libm: Taylor sin and cos. */
#include <stdio.h>
#include <string.h>
#include "nd_cullbox.h"

static void ident(float m[4][4]) { memset(m, 0, sizeof(float) * 16); m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.f; }
static void mul(float r[4][4], const float a[4][4], const float b[4][4]) {
    float t[4][4];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { t[i][j] = 0; for (int k = 0; k < 4; k++) t[i][j] += a[i][k] * b[k][j]; }
    memcpy(r, t, sizeof t);
}
static void sc(float a, float* c, float* s) { float t = 1.f, sn = 0.f, cs = 0.f, x = a; for (int k = 0; k < 14; k++) { if (k % 2 == 0) cs += (k % 4 == 0 ? 1.f : -1.f) * t; else sn += (k % 4 == 1 ? 1.f : -1.f) * t; t *= x / (float)(k + 1); } *c = cs; *s = sn; }
static void rot_y(float m[4][4], float a) { float c, sn; sc(a, &c, &sn); ident(m); m[0][0] = c; m[0][2] = -sn; m[2][0] = sn; m[2][2] = c; }
/* the view: the object at the origin, the camera at (cx, cy, d) yawed by a. row-vector: p_view = p_world x T(-cam) x R_y(a) */
static void view_of(float V[4][4], float cx, float cy, float d, float a) {
    float T[4][4], R[4][4];
    ident(T); T[3][0] = -cx; T[3][1] = -cy; T[3][2] = -d;
    rot_y(R, a);
    mul(V, T, R);
}
/* GL-style frustum, near 1, far 1000: clip z / w in [-1, 1] for z in [-1000, -1] (the far and near planes are z <= w and z >= -w) */
static void persp(float m[4][4]) { memset(m, 0, sizeof(float) * 16); m[0][0] = 1.2f; m[1][1] = 1.5f; m[2][2] = -1001.f / 999.f; m[2][3] = -1.f; m[3][2] = -2000.f / 999.f; }

/* 1 when a sample point of the box is inside the full clip volume (near plane included) */
static int box_visible(const float lo[3], const float hi[3], const float (*M)[4]) {
    for (int i = 0; i <= 4; i++) for (int j = 0; j <= 4; j++) for (int k = 0; k <= 4; k++) {
        float x = lo[0] + (hi[0] - lo[0]) * (float)i / 4.f, y = lo[1] + (hi[1] - lo[1]) * (float)j / 4.f, z = lo[2] + (hi[2] - lo[2]) * (float)k / 4.f;
        float p[4];
        for (int c = 0; c < 4; c++) p[c] = x * M[0][c] + y * M[1][c] + z * M[2][c] + M[3][c];
        if (p[3] > 0.f && p[0] >= -p[3] && p[0] <= p[3] && p[1] >= -p[3] && p[1] <= p[3] && p[2] >= -p[3] && p[2] <= p[3]) return 1;
    }
    return 0;
}

static int bad, nbox, nvis, nfalse;
static void check(const char* tag, float size, float d, float cx, float a, const float lo[3], const float hi[3], const float (*M)[4]) {
    int out = nd_box_out(lo, hi, M, 0.f, 0.f);
    int vis = box_visible(lo, hi, M);
    nbox++;
    if (vis) nvis++;
    if (out && vis) { nfalse++; bad++; if (nfalse <= 8) printf("FALSE REJECT %s size %.0f d %.0f cx %.0f yaw %.2f\n", tag, size, d, cx, a); }
    if (d == 400.f || d == 20.f || (d == 100.f && cx == 0.f)) printf("%-7s size %4.0f d %4.0f cx %4.0f yaw %4.2f out %d vis %d\n", tag, size, d, cx, a, out, vis);
}

int main(void) {
    static const float dist[5] = { 400.f, 200.f, 100.f, 50.f, 20.f };
    static const float yaw[4] = { 0.f, 0.3f, 0.6f, 1.0f };
    float P[4][4], V[4][4], M[4][4];
    persp(P);
    /* gate-like box (mim_11 gate, 60 by 60 by 10 units) and bush-like box (30 cube) at the origin, object space */
    const float gl[3] = { -30.f, -30.f, -5.f }, gh[3] = { 30.f, 30.f, 5.f };
    const float bl[3] = { -15.f, -15.f, -15.f }, bh[3] = { 15.f, 15.f, 15.f };
    for (int di = 0; di < 5; di++) for (int yi = 0; yi < 4; yi++) for (int ci = -6; ci <= 6; ci++) {
        const float d = dist[di], a = yaw[yi], cx = (float)ci * d * 0.1f;
        view_of(V, cx, 0.f, d, a); mul(M, V, P);
        check("gate", 60.f, d, cx, a, gl, gh, (const float(*)[4])M);
        check("bush", 30.f, d, cx, a, bl, bh, (const float(*)[4])M);
    }
    /* camera inside or next to the box: the camera at the origin, the box around it (w crosses 0 in the box corners) */
    for (int yi = 0; yi < 4; yi++) {
        const float a = yaw[yi];
        const float cl[3] = { -40.f, -40.f, -40.f }, ch[3] = { 40.f, 40.f, 40.f };
        view_of(V, 0.f, 0.f, 0.f, a); mul(M, V, P);
        check("inside", 80.f, 0.f, 0.f, a, cl, ch, (const float(*)[4])M);
        view_of(V, 0.f, 0.f, 2.f, a); mul(M, V, P);
        check("nearwz", 80.f, 2.f, 0.f, a, cl, ch, (const float(*)[4])M);
    }
    printf("nd_cull3 boxes %d visible %d false_reject %d\n", nbox, nvis, nfalse);
    if (bad) { printf("nd_cull3 FAIL %d\n", bad); return 1; }
    printf("nd_cull3 OK\n");
    return 0;
}
