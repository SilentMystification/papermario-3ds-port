/* nd_windrot_test.c: host unit windrot (CULL5). A triangle drawn through the port's game matrix chain (game matrix G = P * MV,
 * MV = T(eye, 0, -d) * Rz * Ry * S, post = viewport with sign sy) is kept by the picked cull mode exactly when the geometric
 * front side faces the camera. Uses the real functions nd_entry_wind, nd_wind_eff, nd_post_wind, nd_cull_ccw, nd_tri_wind_rev.
 * The mode is compared with the mode of the baseline (identity, d 400), so no sign convention of PICA is assumed.
 * Truth: visible when det(R) * ((v2-v1) x (v3-v1)) . (-v1) > 0 (v = view space, camera at the origin, R = 3x3 of MV).
 * Screen side s = sign det[X Y W] of the post clip (x, y, w) of the three vertices (projective, valid for w < 0 too).
 * Batch rule: a draw of another winding is emitted reversed (LAG1W), so its screen side flips. */
#include <stdio.h>
#include <string.h>
#include "nd_cullbox.h"
#include "nd_wind_batch.h"

typedef double D4[4][4];

static void dmul(D4 r, const D4 a, const D4 b) {
    D4 t;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            t[i][j] = 0;
            for (int k = 0; k < 4; k++) t[i][j] += a[i][k] * b[k][j];
        }
    memcpy(r, t, sizeof t);
}
static void dident(D4 m) { memset(m, 0, sizeof(D4)); m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.0; }
static double dsin_c(double a, int cosine) {
    const double pi = 3.14159265358979323846;
    while (a > pi) a -= 2.0 * pi;
    while (a < -pi) a += 2.0 * pi;
    double t = cosine ? 1.0 : a, s = 0.0, x2 = a * a;
    for (int k = 0; k < 14; k++) {
        s += t;
        t *= -x2 / (double)(cosine ? (2 * k + 1) * (2 * k + 2) : (2 * k + 2) * (2 * k + 3));
    }
    return s;
}
static void rot_y(D4 m, double deg) { double a = deg * 3.14159265358979323846 / 180.0, c = dsin_c(a, 1), s = dsin_c(a, 0); dident(m); m[0][0] = c; m[0][2] = s; m[2][0] = -s; m[2][2] = c; }
static void rot_z(D4 m, double deg) { double a = deg * 3.14159265358979323846 / 180.0, c = dsin_c(a, 1), s = dsin_c(a, 0); dident(m); m[0][0] = c; m[0][1] = -s; m[1][0] = s; m[1][1] = c; }
static void rot_x(D4 m, double deg) { double a = deg * 3.14159265358979323846 / 180.0, c = dsin_c(a, 1), s = dsin_c(a, 0); dident(m); m[1][1] = c; m[1][2] = s; m[2][1] = -s; m[2][2] = c; }
static void scl(D4 m, double x, double y, double z) { dident(m); m[0][0] = x; m[1][1] = y; m[2][2] = z; }
static double fabs_d(double a) { return a < 0 ? -a : a; }
static double det3d(const D4 m) {
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

#define NRY 24
#define NRZ 24
#define NSC 8
#define NDI 4
#define NSZ 2
#define NEY 2
#define NPS 2
#define NCASE (NRY * NRZ * NSC * NDI * NSZ * NEY * NPS)

typedef struct { float g[4][4]; int wind; int sd; int vis; int ok; unsigned char ry, rz, sc, di, sz, ey, ps; } Case;
static Case cs[NCASE];
static int bad, nfail, nskip;
static int mode_ok[NPS];
static int m0[NPS][NSZ];   /* ccw of the baseline mode per post and size */
static int sbase[NPS][NSZ]; /* screen side of the baseline triangle per post and size */

static const double SZV[NSZ] = { 2.0, 12.0 };
static const double DIV[NDI] = { 400.0, 100.0, 20.0, 5.0 };
static const double EYV[NEY] = { 0.0, 0.05 };
static const double PSY[NPS] = { 120.0, -120.0 };

/* the triangle in model space: CCW seen from +z (outward normal +z) */
static const double TRI[3][3] = { { -1, -1, 0 }, { 1, -1, 0 }, { 0, 1, 0 } };

/* one draw: returns its screen side and visibility in the port's sense */
static int draw(int ry, int rz, int rx, int sc, int di, int sz, int ey, int ps, float g[4][4], int* sd, int* vis) {
    D4 mr, mz, mxr, ms, mm, mt, mv, pr, gd;
    double sx = (sc & 1) ? -1 : 1, sy = (sc & 2) ? -1 : 1, sn = (sc & 4) ? -1 : 1;
    double size = SZV[sz];
    rot_y(mr, 15.0 * ry); rot_z(mz, 15.0 * rz); rot_x(mxr, 15.0 * rx); scl(ms, sx, sy, sn);
    dmul(mm, mz, mr); dmul(mm, mm, mxr); dmul(mm, mm, ms);
    dident(mt); mt[0][3] = EYV[ey] - 0.0; mt[2][3] = -DIV[di];
    dmul(mv, mt, mm);
    memset(pr, 0, sizeof pr);
    pr[0][0] = 1.2; pr[1][1] = 1.5; pr[2][2] = -1.1; pr[2][3] = -0.2; pr[3][2] = -1.0;
    dmul(gd, pr, mv);
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) g[i][j] = (float)gd[i][j];

    /* clip (x, y, w) per vertex, and the view-space points */
    double X[3], Y[3], W[3], v[3][3];
    for (int i = 0; i < 3; i++) {
        double p[4] = { TRI[i][0] * size, TRI[i][1] * size, TRI[i][2] * size, 1.0 }, c[4], q[4];
        for (int r = 0; r < 4; r++) { c[r] = 0; q[r] = 0; for (int k = 0; k < 4; k++) { c[r] += gd[r][k] * p[k]; q[r] += mv[r][k] * p[k]; } }
        X[i] = 160.0 * c[0];   /* post row 0 (x scale 160) */
        Y[i] = PSY[ps] * c[1]; /* post row 1 (y scale sy) */
        W[i] = c[3];
        v[i][0] = q[0]; v[i][1] = q[1]; v[i][2] = q[2];
    }
    double d = X[0] * (Y[1] * W[2] - Y[2] * W[1]) - Y[0] * (X[1] * W[2] - X[2] * W[1]) + W[0] * (X[1] * Y[2] - X[2] * Y[1]);
    double mx = 0, my = 0, mw = 0;
    for (int i = 0; i < 3; i++) { if (fabs_d(X[i]) > mx) mx = fabs_d(X[i]); if (fabs_d(Y[i]) > my) my = fabs_d(Y[i]); if (fabs_d(W[i]) > mw) mw = fabs_d(W[i]); }
    int ok_s = fabs_d(d) > 1e-9 * mx * my * mw;
    *sd = d > 0 ? 1 : -1;
    /* visible: the front (outward) side faces the camera */
    double n[3] = { (v[1][1] - v[0][1]) * (v[2][2] - v[0][2]) - (v[1][2] - v[0][2]) * (v[2][1] - v[0][1]),
                    (v[1][2] - v[0][2]) * (v[2][0] - v[0][0]) - (v[1][0] - v[0][0]) * (v[2][2] - v[0][2]),
                    (v[1][0] - v[0][0]) * (v[2][1] - v[0][1]) - (v[1][1] - v[0][1]) * (v[2][0] - v[0][0]) };
    double facing = n[0] * -v[0][0] + n[1] * -v[0][1] + n[2] * -v[0][2];
    double detr = det3d(mv);
    double nn = fabs_d(n[0]) + fabs_d(n[1]) + fabs_d(n[2]);
    double vv = fabs_d(v[0][0]) + fabs_d(v[0][1]) + fabs_d(v[0][2]);
    int ok_f = fabs_d(facing) > 1e-9 * nn * vv;
    *vis = (detr * facing) > 0 ? 1 : 0;
    return ok_s && ok_f; /* 0: the camera lies in the triangle plane or the triangle is edge-on: no truth */
}

static int check_base(void) {
    int ok = 1;
    for (int ps = 0; ps < NPS; ps++) {
        float g[4][4];
        float post[4][4] = { { 160, 0, 0, 0 }, { 0, (float)PSY[ps], 0, 0 }, { 0, 0, 0.5f, 0 }, { 0, 0, 0, 1 } };
        int gvw = nd_post_wind((const float(*)[4])post);
        mode_ok[ps] = gvw;
        for (int sz = 0; sz < NSZ; sz++) {
            int sd, vis;
            if (!draw(0, 0, 0, 0, 0, sz, 0, ps, g, &sd, &vis)) { ok = 0; printf("windrot FAIL baseline degenerate\n"); }
            if (!vis) { ok = 0; printf("windrot FAIL baseline not visible post %d size %d\n", ps, sz); }
            sbase[ps][sz] = sd;
            m0[ps][sz] = nd_cull_ccw(nd_entry_wind(gvw, g, NULL), 1);
        }
    }
    return ok;
}

static int kept(int ps, int sz, int ccw, int sd) { return ((ccw == m0[ps][sz]) == (sd == sbase[ps][sz])); }

static void report_fail(const char* what, int i, int ccw, int sd, int vis, int kp) {
    nfail++;
    if (nfail <= 10) {
        const Case* c = &cs[i];
        printf("windrot FAIL %s: ry %d rz %d sc %d dist %g size %g eye %g post %g wind %d side %d vis %d kept %d\n", what,
               c->ry * 15, c->rz * 15, c->sc, DIV[c->di], SZV[c->sz], EYV[c->ey], PSY[c->ps], c->wind, sd, vis, kp);
        (void)ccw;
    }
}

int main(void) {
    int ncases = 0, nbatch = 0;
    if (!check_base()) bad++;
    for (int ps = 0; ps < NPS; ps++)
        for (int sz = 0; sz < NSZ; sz++)
            for (int ry = 0; ry < NRY; ry++)
                for (int rz = 0; rz < NRZ; rz++)
                    for (int sc = 0; sc < NSC; sc++)
                        for (int di = 0; di < NDI; di++)
                            for (int ey = 0; ey < NEY; ey++) {
                                Case* c = &cs[ncases++];
                                int sd, vis;
                                c->ry = (unsigned char)ry; c->rz = (unsigned char)rz; c->sc = (unsigned char)sc; c->di = (unsigned char)di;
                                c->sz = (unsigned char)sz; c->ey = (unsigned char)ey; c->ps = (unsigned char)ps;
                                c->ok = draw(ry, rz, 0, sc, di, sz, ey, ps, c->g, &sd, &vis);
                                c->sd = sd; c->vis = vis;
                                if (!c->ok) nskip++;
                                float post_s[4][4] = { { 160, 0, 0, 0 }, { 0, (float)PSY[ps], 0, 0 }, { 0, 0, 0.5f, 0 }, { 0, 0, 0, 1 } };
                                c->wind = nd_entry_wind(nd_post_wind((const float(*)[4])post_s), c->g, NULL);
                            }
    /* single draws: the mode of the draw keeps its visible triangles */
    for (int i = 0; i < ncases; i++) {
        Case* c = &cs[i];
        if (!c->ok) continue;
        int ccw = nd_cull_ccw(c->wind, 1);
        int kp = kept(c->ps, c->sz, ccw, c->sd);
        if (kp != c->vis) { bad++; report_fail("single", i, ccw, c->sd, c->vis, kp); }
    }
    /* batch: the first draw opens the batch with its winding; the second draw of another winding is emitted reversed */
    for (int i = 0; i < ncases; i++) {
        Case* a = &cs[i];
        for (int k = 0; k < 2; k++) {
            int j = (int)(((unsigned)i * 7919u + (unsigned)k * 104729u + 13u) % (unsigned)ncases);
            Case* b = &cs[j];
            if (b->ps != a->ps || b->sz != a->sz || !b->ok) continue;
            int rev = nd_tri_wind_rev(b->wind, a->wind);
            int sd = rev ? -b->sd : b->sd;
            int ccw = nd_cull_ccw(a->wind, 1);
            int kp = kept(b->ps, b->sz, ccw, sd);
            nbatch++;
            if (kp != b->vis) { bad++; report_fail("batch", j, ccw, sd, b->vis, kp); }
        }
    }
    /* X rotation (CULL7: the flo_24 water squares o219, o220 are XLU and RotateModel about X): single draws, rx 0 to 23 (15 degree steps) */
    int nx = 0, nxskip = 0;
    for (int ps = 0; ps < NPS; ps++)
        for (int sz = 0; sz < NSZ; sz++)
            for (int rx = 0; rx < 24; rx++)
                for (int ry = 0; ry < NRY; ry += 5)
                    for (int sc = 0; sc < NSC; sc++)
                        for (int di = 0; di < NDI; di++)
                            for (int ey = 0; ey < NEY; ey++) {
                                float g[4][4];
                                int sd, vis;
                                int ok = draw(ry, 0, rx, sc, di, sz, ey, ps, g, &sd, &vis);
                                if (!ok) { nxskip++; continue; }
                                float post_s[4][4] = { { 160, 0, 0, 0 }, { 0, (float)PSY[ps], 0, 0 }, { 0, 0, 0.5f, 0 }, { 0, 0, 0, 1 } };
                                int wind = nd_entry_wind(nd_post_wind((const float(*)[4])post_s), g, NULL);
                                int ccw = nd_cull_ccw(wind, 1);
                                int kp = kept(ps, sz, ccw, sd);
                                nx++;
                                if (kp != vis) { bad++; nfail++; if (nfail <= 10) printf("windrot FAIL rotx: rx %d ry %d sc %d dist %g size %g post %g side %d vis %d kept %d\n", rx * 15, ry * 15, sc, DIV[di], SZV[sz], PSY[ps], sd, vis, kp); }
                            }
    printf("windrot: x-rotation draws %d degenerate skipped %d\n", nx, nxskip);
    printf("windrot: cases %d degenerate skipped %d batch draws %d failing %d\n", ncases, nskip, nbatch, nfail);
    if (bad) { printf("windrot FAIL\n"); return 1; }
    printf("windrot PASS\n");
    return 0;
}
