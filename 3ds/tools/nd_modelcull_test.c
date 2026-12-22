/* nd_modelcull_test.c: host unit modelcull (CULL6). The game-side model box cull (pm_box_culled, include/pm_modelcull.h)
 * must never remove a box with a sample point inside the clip volume (w > 0, |x| <= wsCullX w, |y| <= w, z >= -w).
 * The reference rule is the old model.c corner test (TEST_POINT_VISIBILITY over 8 corners, keep when ONE corner is inside);
 * its false culls are counted too, so the unit shows the bug the old rule has. Sampling: 5 x 5 x 5 points per box.
 * Cases: distances 400, 200, 100, 50, 20, 10, 5; box half sizes 0.5 to 60 (full size under 100); offsets -60 to 60;
 * wsCullX 1.0 and 1.25; aspect 4:3 and 4:3 x 1.25. Prints the first 10 failing cases of the new rule. Exit 1 on any failure. */
#include <stdio.h>
#include <string.h>
#include "pm_modelcull.h"

typedef float M4[4][4];

static void persp(M4 m, float fovDeg, float aspect, float n, float f) {
    /* f = 1 / tan(fov / 2) from a 3-term series on the half angle; the unit needs only a plausible value. */
    float a = fovDeg * 3.14159265f / 360.0f;
    float t = a + a * a * a / 3.0f + 2.0f * a * a * a * a * a / 15.0f;
    float ff = 1.0f / t;
    memset(m, 0, sizeof(M4));
    m[0][0] = ff / aspect;
    m[1][1] = ff;
    m[2][2] = (f + n) / (n - f);
    m[2][3] = -1.0f;
    m[3][2] = 2.0f * f * n / (n - f);
}

/* Reference: the old model.c corner rule (kept when any corner passes zComp > -1, |x| <= ws, |y| <= 1). */
static int legacy_culled(const M4 m, float cx, float cy, float cz, float hx, float hy, float hz, float ws) {
    int i;
    for (i = 0; i < 8; i++) {
        float x = cx + ((i & 1) ? hx : -hx), y = cy + ((i & 2) ? hy : -hy), z = cz + ((i & 4) ? hz : -hz);
        float px = m[0][0] * x + m[1][0] * y + m[2][0] * z + m[3][0];
        float py = m[0][1] * x + m[1][1] * y + m[2][1] * z + m[3][1];
        float pz = m[0][2] * x + m[1][2] * y + m[2][2] * z + m[3][2];
        float pw = m[0][3] * x + m[1][3] * y + m[2][3] * z + m[3][3];
        float iw, zc, xc, yc;
        if (pw == 0.0f) return 0;
        iw = 1.0f / pw;
        xc = px * iw; yc = py * iw; zc = pz * iw;
        if (zc > -1.0f && xc >= -ws && xc <= ws && yc >= -1.0f && yc <= 1.0f) return 0;
    }
    return 1;
}

/* Ground truth: some sample point of the box is inside the clip volume. */
static int visible_truth(const M4 m, float cx, float cy, float cz, float hx, float hy, float hz, float ws) {
    int ix, iy, iz;
    for (ix = 0; ix < 5; ix++)
        for (iy = 0; iy < 5; iy++)
            for (iz = 0; iz < 5; iz++) {
                float x = cx + hx * (ix * 0.5f - 1.0f), y = cy + hy * (iy * 0.5f - 1.0f), z = cz + hz * (iz * 0.5f - 1.0f);
                float px = m[0][0] * x + m[1][0] * y + m[2][0] * z + m[3][0];
                float py = m[0][1] * x + m[1][1] * y + m[2][1] * z + m[3][1];
                float pz = m[0][2] * x + m[1][2] * y + m[2][2] * z + m[3][2];
                float pw = m[0][3] * x + m[1][3] * y + m[2][3] * z + m[3][3];
                if (pw > 0.0f && px >= -ws * pw && px <= ws * pw && py >= -pw && py <= pw && pz >= -pw) return 1;
            }
    return 0;
}

static const float DIST[] = { 400.0f, 200.0f, 100.0f, 50.0f, 20.0f, 10.0f, 5.0f };
static const float HALF[] = { 0.5f, 3.0f, 8.0f, 15.0f, 25.0f, 35.0f, 45.0f, 60.0f };
static const float OFF[] = { -60.0f, -30.0f, -12.0f, 0.0f, 9.0f, 25.0f, 60.0f };
static const float WS[] = { 1.0f, 1.25f };
static const float ASP[] = { 4.0f / 3.0f, 4.0f / 3.0f * 1.25f };

int main(void) {
    M4 m;
    int nd, nh, nw, na, hx, hy, hz, ox, oy, oz, nf = 0, legacyBad = 0, total = 0, newBad = 0, shown = 0;
    for (na = 0; na < 2; na++)
    for (nw = 0; nw < 2; nw++)
    for (nd = 0; nd < 7; nd++) {
        persp(m, 60.0f, ASP[na], 10.0f, 4000.0f);
        for (nh = 0; nh < 8; nh++)
        for (hx = 0; hx < 8; hx++)
        for (hy = 0; hy < 4; hy++)
        for (hz = 0; hz < 2; hz++)
        for (ox = 0; ox < 7; ox++)
        for (oy = 0; oy < 3; oy++)
        for (oz = 0; oz < 2; oz++) {
            float cx = OFF[ox], cy = OFF[oy] * 0.5f, cz = DIST[nd] + (oz ? 3.0f : 0.0f);
            float sx = HALF[hx], sy = HALF[hy] * (nh + 1) / 8.0f, sz = HALF[hz] * (nh + 1) / 8.0f;
            int vis, cnew, cold;
            if (sx * 2.0f >= 100.0f) continue; /* only models under 100 units are bounds-culled */
            vis = visible_truth(m, cx, cy, -cz, sx, sy, sz, WS[nw]);
            cnew = pm_box_culled(m, cx, cy, -cz, sx, sy, sz, WS[nw]);
            cold = legacy_culled(m, cx, cy, -cz, sx, sy, sz, WS[nw]);
            total++;
            if (vis && cold) legacyBad++;
            if (vis && cnew) {
                newBad++;
                if (shown < 10) {
                    printf("FAIL new cull: asp %d ws %.2f dist %.0f centre (%.1f %.1f) half (%.1f %.1f %.1f)\n",
                           na, WS[nw], DIST[nd], cx, cy, sx, sy, sz);
                    shown++;
                }
            }
        }
    }
    printf("modelcull: cases %d  new false culls %d  old-rule false culls %d\n", total, newBad, legacyBad);
    nf = newBad;
    if (nf != 0 || legacyBad == 0) {
        printf("modelcull FAILED\n");
        return 1;
    }
    printf("modelcull OK\n");
    return 0;
}
