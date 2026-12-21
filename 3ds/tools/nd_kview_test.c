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
    if (!bad) printf("kview ok\n");
    return bad != 0;
}
