/* nd_cull7_test.c: CULL7 table. The group box test (nd_cullbox.h, nd_box_out, and the stereo two-eye rule) with the real box sizes of the
 * mim_11 supports and gates (from the model list of 3ds/tools/modellist_dump.py: hasi 354x288x354, kabe 332x288x332, waku1 367x38x367,
 * waku2 400x346x400, hasi2 162x100x162, gate h_mon1 36.9x50x36.9, h_mon2 34.6x50x34.6) at camera distances 400 down to 5.
 * A false reject is a box that the test removes while a sample point of the box lies inside the clip volume (near plane included).
 * Stereo: the shader moves clip x by s * (w - cw) for the eyes s = +e and -e (cc = e * cw, as dlc_box_out); a point is visible when it is
 * inside for one eye. Row-vector products (p = v x M). The count of false rejects must be 0. */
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
static void view_of(float V[4][4], float cx, float cy, float d, float a) {
    float T[4][4], R[4][4];
    ident(T); T[3][0] = -cx; T[3][1] = -cy; T[3][2] = -d;
    rot_y(R, a);
    mul(V, T, R);
}
static void persp(float m[4][4]) { memset(m, 0, sizeof(float) * 16); m[0][0] = 1.2f; m[1][1] = 1.5f; m[2][2] = -1001.f / 999.f; m[2][3] = -1.f; m[3][2] = -2000.f / 999.f; }

static const float EYE = 0.02f, CW = 10.f;

/* 1 when a sample point of the box is inside the clip volume of the view M, eye shift sh on clip x (sh = 0 mono) */
static int box_visible_eye(const float lo[3], const float hi[3], const float (*M)[4], float sh) {
    for (int i = 0; i <= 4; i++) for (int j = 0; j <= 4; j++) for (int k = 0; k <= 4; k++) {
        float x = lo[0] + (hi[0] - lo[0]) * (float)i / 4.f, y = lo[1] + (hi[1] - lo[1]) * (float)j / 4.f, z = lo[2] + (hi[2] - lo[2]) * (float)k / 4.f;
        float p[4];
        for (int c = 0; c < 4; c++) p[c] = x * M[0][c] + y * M[1][c] + z * M[2][c] + M[3][c];
        p[0] += sh * (p[3] - CW);
        if (p[3] > 0.f && p[0] >= -p[3] && p[0] <= p[3] && p[1] >= -p[3] && p[1] <= p[3] && p[2] >= -p[3] && p[2] <= p[3]) return 1;
    }
    return 0;
}

static int bad, nbox, nvis, nfalse, nstereo;
static void check(const char* tag, float size, float d, float cx, float a, const float lo[3], const float hi[3], const float (*M)[4]) {
    int out = nd_box_out(lo, hi, M, 0.f, 0.f);
    int vis = box_visible_eye(lo, hi, M, 0.f);
    nbox++;
    if (vis) nvis++;
    if (out && vis) { nfalse++; bad++; if (nfalse <= 8) printf("FALSE REJECT %s size %.0f d %.0f cx %.0f yaw %.2f\n", tag, size, d, cx, a); }
    /* stereo: out only when out under both eyes (dlc_box_out_stereo), visible when inside for either eye */
    int outs = nd_box_out(lo, hi, M, EYE, EYE * CW);
    int vs = box_visible_eye(lo, hi, M, EYE) || box_visible_eye(lo, hi, M, -EYE);
    nstereo++;
    if (outs && vs) { nfalse++; bad++; if (nfalse <= 8) printf("FALSE REJECT stereo %s size %.0f d %.0f cx %.0f yaw %.2f\n", tag, size, d, cx, a); }
    if (d == 400.f || d == 5.f) printf("%-7s size %4.0f d %4.0f cx %4.0f yaw %4.2f out %d vis %d stereo_out %d\n", tag, size, d, cx, a, out, vis, outs);
}

int main(void) {
    static const float dist[7] = { 400.f, 200.f, 100.f, 50.f, 20.f, 10.f, 5.f };
    static const float yaw[4] = { 0.f, 0.3f, 0.6f, 1.0f };
    /* name, full size x, y, z (object space, centred on the origin) */
    static const struct { const char* name; float sx, sy, sz; } box[7] = {
        { "hasi", 354.f, 288.f, 354.f }, { "kabe", 332.f, 288.f, 332.f }, { "waku1", 367.f, 38.f, 367.f },
        { "waku2", 400.f, 346.f, 400.f }, { "hasi2", 162.f, 100.f, 162.f }, { "h_mon1", 36.9f, 50.f, 36.9f }, { "h_mon2", 34.6f, 50.f, 34.6f },
    };
    float P[4][4], V[4][4], M[4][4];
    persp(P);
    for (int b = 0; b < 7; b++) {
        const float lo[3] = { -box[b].sx * 0.5f, -box[b].sy * 0.5f, -box[b].sz * 0.5f }, hi[3] = { box[b].sx * 0.5f, box[b].sy * 0.5f, box[b].sz * 0.5f };
        for (int di = 0; di < 7; di++) for (int yi = 0; yi < 4; yi++) for (int ci = -6; ci <= 6; ci++) {
            const float d = dist[di], a = yaw[yi], cx = (float)ci * d * 0.1f;
            /* the box centre at distance d in front of the eye: the camera is at (cx, 0, d) looking at the origin */
            view_of(V, cx, 0.f, d, a); mul(M, V, P);
            check(box[b].name, box[b].sx, d, cx, a, lo, hi, (const float(*)[4])M);
        }
    }
    printf("nd_cull7 boxes %d visible %d stereo %d false_reject %d\n", nbox, nvis, nstereo, nfalse);
    if (bad) { printf("nd_cull7 FAIL %d\n", bad); return 1; }
    printf("nd_cull7 OK\n");
    return 0;
}
