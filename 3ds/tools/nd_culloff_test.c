/* nd_culloff_test.c: host test of the CPU cull switch pm_cpu_cull (pm_options.c, FLK9). The callers pass !pm_cpu_cull to nd_rej_rm, nd_tri_out_view,
 * nd_box_out_sw and nd_box_out_view_sw (nd_cullbox.h). Off: the same result as the code without the switch, for every input. On: no triangle is
 * rejected and no box is out, for every input. Recorded input: the box of the shrub group (kview test) and the two views of an L frame. */
#include <stdio.h>
#include <string.h>
#include "nd_cullbox.h"

static int bad;
#define EQ(a, b) do { if ((a) != (b)) { bad++; printf("culloff FAIL line %d: %d != %d\n", __LINE__, (int)(a), (int)(b)); } } while (0)

static void ident(float m[4][4]) { memset(m, 0, sizeof(float) * 16); m[0][0] = m[1][1] = m[2][2] = m[3][3] = 1.f; }

int main(void) {
    const float lo[3] = { -0.5f, -0.5f, 0.f }, hi[3] = { 0.5f, 0.5f, 1.f };
    float L[4][4], K[4][4];
    /* L: the camera pan moves the box out of the left x plane. K: the box is on screen. */
    ident(L); L[3][0] = -20.f;
    ident(K);

    /* ring reject: all 64 clip-bit values per corner, the same triangle under L and K, both masks */
    for (unsigned v = 0; v < 64; v++) {
        for (unsigned w = 0; w < 64; w += 7) {
            EQ(nd_tri_out_view(v, v, v, w, w, w, nd_rej_rm(0x2f, 0), 1), nd_tri_out_view(v, v, v, w, w, w, 0x2f, 1));   /* off: as before */
            EQ(nd_tri_out_view(v, v, v, w, w, w, nd_rej_rm(0x2c, 0), 1), nd_tri_out_view(v, v, v, w, w, w, 0x2c, 1));   /* off, wide mask */
            EQ(nd_tri_out_view(v, v, v, w, w, w, nd_rej_rm(0x2f, 0), 0), nd_tri_out_view(v, v, v, w, w, w, 0x2f, 0));   /* off, no K copy */
            EQ(nd_tri_out_view(v, v, v, w, w, w, nd_rej_rm(0x2f, 1), 1), 0);   /* on: never rejected */
            EQ(nd_tri_out_view(v, v, v, w, w, w, nd_rej_rm(0x2c, 1), 0), 0);   /* on, wide mask, no K copy */
        }
    }
    EQ(nd_tri_out_view(1, 1, 1, 1, 1, 1, 0x2f, 1), 1);                /* the reject still works with the switch off */
    EQ(nd_tri_out_view(1, 1, 1, 1, 1, 1, nd_rej_rm(0x2f, 1), 1), 0);  /* and is gone with it on */
    EQ(nd_rej_rm(0x2f, 0), 0x2f);
    EQ(nd_rej_rm(0x2c, 0), 0x2c);
    EQ(nd_rej_rm(0x2f, 1), 0u);
    EQ(nd_rej_rm(0x2f, !0 /* pm_cpu_cull at boot 0: the GPU culls, no CPU reject */), 0u);

    /* object box: out under L, in under K (the L frame pan) and in both views */
    EQ(nd_box_out_sw(lo, hi, (const float(*)[4])L, 0.f, 0.f, 0), nd_box_out(lo, hi, (const float(*)[4])L, 0.f, 0.f));
    EQ(nd_box_out_sw(lo, hi, (const float(*)[4])L, 0.f, 0.f, 0), 1);
    EQ(nd_box_out_sw(lo, hi, (const float(*)[4])L, 0.f, 0.f, 1), 0);  /* on: never out */
    EQ(nd_box_out_sw(lo, hi, (const float(*)[4])K, 0.f, 0.f, 0), 0);  /* in view: not out, as before */
    EQ(nd_box_out_sw(lo, hi, (const float(*)[4])K, 0.f, 0.f, 1), 0);
    EQ(nd_box_out_view_sw(lo, hi, (const float(*)[4])L, (const float(*)[4])K, 1, 0.f, 0.f, 0),
       nd_box_out_view(lo, hi, (const float(*)[4])L, (const float(*)[4])K, 1, 0.f, 0.f));   /* off: as before */
    EQ(nd_box_out_view_sw(lo, hi, (const float(*)[4])L, (const float(*)[4])K, 1, 0.f, 0.f, 0), 0);  /* K view in: drawn */
    EQ(nd_box_out_view_sw(lo, hi, (const float(*)[4])L, (const float(*)[4])L, 1, 0.f, 0.f, 0), 1);  /* out under both: out */
    EQ(nd_box_out_view_sw(lo, hi, (const float(*)[4])L, (const float(*)[4])L, 1, 0.f, 0.f, 1), 0);  /* on: never out */
    EQ(nd_box_out_view_sw(lo, hi, (const float(*)[4])L, (const float(*)[4])L, 0, 0.f, 0.f, 1), 0);
    EQ(nd_box_out_view_sw(lo, hi, (const float(*)[4])L, (const float(*)[4])K, 0, 0.f, 0.f, 0),
       nd_box_out_view(lo, hi, (const float(*)[4])L, (const float(*)[4])K, 0, 0.f, 0.f));   /* off, no K copy: as before */

    if (bad) { printf("culloff: %d FAIL\n", bad); return 1; }
    printf("culloff OK\n");
    return 0;
}
