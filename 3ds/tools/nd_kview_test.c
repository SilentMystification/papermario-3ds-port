/* nd_kview_test.c: host test of the group box test under the K view of an L frame (INTERPB1, plan_interp.md).
 * The old path is nd_box_out under the L view alone (the culled group of the game, the snapped shrub). The new path is nd_box_out_view:
 * a group is out only when it is out under both the L view and the K view (the K copy draws the same group).
 * Recorded input: a group box of a static list (the shrub: x -0.5..0.5, y -0.5..0.5, z 0..1) and two views that differ by a camera translation. */
#include <stdio.h>
#include <string.h>
#include "nd_cullbox.h"

static int bad;
#define EQ(a, b) do { if ((a) != (b)) { bad++; printf("kview FAIL line %d: %d != %d\n", __LINE__, (int)(a), (int)(b)); } } while (0)

static void ident(float m[4][4]) { memset(m, 0, sizeof(float) * 16); m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.f; }


/* WIND1: row-vector products (a x b, as guMtxCatF) and the synthetic game matrices of the winding rule */
static void mul(float r[4][4], const float a[4][4], const float b[4][4]) {
    float t[4][4];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { t[i][j] = 0; for (int k = 0; k < 4; k++) t[i][j] += a[i][k] * b[k][j]; }
    memcpy(r, t, sizeof t);
}
/* Taylor sin and cos for |a| < 2 (no libm link in the host script) */
static void sc(float a, float* c, float* s) { float t = 1.f, sn = 0.f, cs = 0.f, x = a; for (int k = 0; k < 14; k++) { if (k % 2 == 0) cs += (k % 4 == 0 ? 1.f : -1.f) * t; else sn += (k % 4 == 1 ? 1.f : -1.f) * t; t *= x / (float)(k + 1); } *c = cs; *s = sn; }
static void rot_y(float m[4][4], float a) { float c, sn; sc(a, &c, &sn); ident(m); m[0][0] = c; m[0][2] = -sn; m[2][0] = sn; m[2][2] = c; }
static void rot_x(float m[4][4], float a) { float c, sn; sc(a, &c, &sn); ident(m); m[1][1] = c; m[1][2] = sn; m[2][1] = -sn; m[2][2] = c; }
static void rot_z(float m[4][4], float a) { float c, sn; sc(a, &c, &sn); ident(m); m[0][0] = c; m[0][1] = sn; m[1][0] = -sn; m[1][1] = c; }
static void scl(float m[4][4], float x, float y, float z) { ident(m); m[0][0] = x; m[1][1] = y; m[2][2] = z; }
/* a typical N64 perspective: P00, P11 > 0, P22 < 0, w = -z */
static void persp(float m[4][4]) { memset(m, 0, sizeof(float) * 16); m[0][0] = 1.2f; m[1][1] = 1.5f; m[2][2] = -1.1f; m[2][3] = -1.f; m[3][2] = -0.2f; }

int main(void) {
    const float lo[3] = { -0.5f, -0.5f, 0.f }, hi[3] = { 0.5f, 0.5f, 1.f };
    float L[4][4], K[4][4], S[4][4];
    /* L: the camera pan of the interpolated frame moves the box out of the left x plane (x + w < 0). K: the key camera has the box on screen. */
    ident(L); L[3][0] = -20.f;
    ident(K);
    ident(S); /* same view under both */
    /* the old path: the L view alone */
    EQ(nd_box_out(lo, hi, (const float(*)[4])L, 0.f, 0.f), 1);
    /* the K view alone: the box is on screen */
    EQ(nd_box_out(lo, hi, (const float(*)[4])K, 0.f, 0.f), 0);
    /* new path with a K copy: out under L alone is still drawn */
    EQ(nd_box_out_view(lo, hi, (const float(*)[4])L, (const float(*)[4])K, 1, 0.f, 0.f), 0);
    /* no K copy (tw 0): the L view decides, as before */
    EQ(nd_box_out_view(lo, hi, (const float(*)[4])L, (const float(*)[4])K, 0, 0.f, 0.f), 1);
    /* equal views: the new path equals the old path (no change in a still frame) */
    EQ(nd_box_out_view(lo, hi, (const float(*)[4])S, (const float(*)[4])S, 1, 0.f, 0.f), nd_box_out(lo, hi, (const float(*)[4])S, 0.f, 0.f));
    EQ(nd_box_out_view(lo, hi, (const float(*)[4])L, (const float(*)[4])L, 1, 0.f, 0.f), 1);
    /* out under both views: still culled */
    { float K2[4][4]; ident(K2); K2[3][0] = -30.f;
      EQ(nd_box_out_view(lo, hi, (const float(*)[4])L, (const float(*)[4])K2, 1, 0.f, 0.f), 1); }
    /* the same union on the right plane (x - w > 0): out on the L view, visible on the K view */
    { float R[4][4]; ident(R); R[3][0] = 20.f;
      EQ(nd_box_out_view(lo, hi, (const float(*)[4])R, (const float(*)[4])K, 1, 0.f, 0.f), 0); }
    /* ring path (INTERPB1): a triangle is rejected only when out under both views; the reject bits are plane bits (x+w 1, x-w 2, y+w 4, y-w 8) */
    EQ(nd_tri_out_view(1, 1, 1, 0, 0, 0, 0x2f, 0), 1);  /* no K copy: the L reject, as before */
    EQ(nd_tri_out_view(1, 1, 1, 0, 0, 0, 0x2f, 1), 0);  /* out under L, in under K: drawn */
    EQ(nd_tri_out_view(1, 1, 1, 1, 1, 1, 0x2f, 1), 1);  /* out under both: rejected */
    EQ(nd_tri_out_view(1, 1, 0, 1, 1, 1, 0x2f, 1), 0);  /* L triangle not all out: no reject */
    EQ(nd_tri_out_view(2, 2, 2, 2, 2, 2, 0x2c, 1), 0);  /* the wide reject mask: plane bit 2 is masked off */
    /* FORESTFX2: each view rejects on its own plane (L on bit 1, K on bit 2): the union rule rejects when both views are out */
    EQ(nd_tri_out_view(2, 2, 2, 4, 4, 4, 0x2f, 1), 1);  /* L out on x-w, K out on y+w: both views out */
    EQ(nd_tri_out_view(2, 2, 2, 0, 0, 0, 0x2f, 1), 0);  /* L out, K in on every plane: drawn */
    EQ(nd_tri_out_view(1, 1, 1, 1, 1, 0, 0x2f, 1), 0);  /* K out on two corners only: the AND is 0, drawn */
    EQ(nd_tri_out_view(2, 2, 2, 4, 4, 4, 0x2c, 1), 0);  /* wide mask: the L bit 1 is masked off, drawn */
    EQ(nd_tri_out_view(4, 4, 4, 4, 4, 4, 0x2c, 1), 1);  /* wide mask keeps y+w: out under both, rejected */
    EQ(nd_tri_out_view(1, 1, 1, 2, 2, 2, 0x2f, 0), 1);  /* no K copy: the L view alone decides (x+w rejects) */
    /* WIND1: the game matrix sign (rows 0..2, cols 0..2 of the combined matrix) sets the cull side with the post sign gvw */
    { float P[4][4], Ry[4][4], Rx[4][4], Rz[4][4], S[4][4], G[4][4], Gm[4][4], Sh[4][4];
      persp(P);
      rot_y(Ry, 0.7f); rot_x(Rx, 0.3f); rot_z(Rz, -0.4f);
      mul(G, Ry, P);                                  /* a rotated model */
      EQ(nd_det3_sign((const float(*)[4])G), -1);     /* typical: the old rule */
      EQ(nd_wind_eff(1, (const float(*)[4])G), 1);
      EQ(nd_wind_eff(-1, (const float(*)[4])G), -1);
      for (int q = 0; q < 8; q++) { float a = 0.37f * (float)q; rot_y(Ry, a); mul(G, Ry, P); EQ(nd_det3_sign((const float(*)[4])G), -1); } /* yaw keeps the sign */
      scl(S, -1.f, 1.f, 1.f); mul(Gm, S, Ry); mul(Gm, Gm, P); /* mirrored model: negative x scale */
      EQ(nd_det3_sign((const float(*)[4])Gm), 1);
      EQ(nd_wind_eff(1, (const float(*)[4])Gm), -1);  /* flips with the mirror */
      EQ(nd_wind_eff(-1, (const float(*)[4])Gm), 1);
      /* mirrored view (post sign -1) with a mirrored game matrix: the two flips cancel */
      EQ(nd_wind_eff(-1, (const float(*)[4])Gm), 1);
      EQ(nd_wind_eff(-1, (const float(*)[4])G), -1);  /* mirrored view alone: typical game, flipped side */
      /* shadow (entity.c update_shadow_transform_matrix): rot.y = -yaw (ALWAYS_FACE_CAMERA), tilts rot.x, rot.z, scale, translation */
      for (int q = 0; q < 8; q++) {
        float yaw = -0.5f + 0.2f * (float)q;
        float Tt[4][4]; ident(Tt); Tt[3][0] = 10.f; Tt[3][1] = 2.f; Tt[3][2] = -30.f;
        rot_x(Rx, 0.25f); rot_z(Rz, 0.1f); rot_y(Ry, -yaw); scl(S, 0.8f, 1.f, 0.8f);
        mul(Sh, Rz, Rx); mul(Sh, Ry, Sh); mul(Sh, S, Sh); mul(Sh, Sh, Tt); mul(Sh, Sh, P);  /* positive scale: the typical side */
        EQ(nd_wind_eff(1, (const float(*)[4])Sh), 1);
        scl(S, -0.8f, 1.f, 0.8f); mul(Sh, Rz, Rx); mul(Sh, Ry, Sh); mul(Sh, S, Sh); mul(Sh, Sh, Tt); mul(Sh, Sh, P); /* negative entity scale: mirrored shadow */
        EQ(nd_wind_eff(1, (const float(*)[4])Sh), -1);
      }
    }
    if (!bad) printf("kview ok\n");
    return bad != 0;
}
