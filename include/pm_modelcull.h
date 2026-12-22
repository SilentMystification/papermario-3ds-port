/* pm_modelcull.h: game-side bounds cull of a model (model.c, MODEL_FLAG_DO_BOUNDS_CULLING), CULL6.
 * The box is the model center plus or minus its half sizes. The box is culled only when every corner lies
 * outside one clip plane (or behind the eye). The old rule kept a model when one corner was inside, so a box
 * wider than the view with all corners beyond the left and right edges was dropped (gate or support close to
 * the camera). Clip coords are affine in the world point, so a box whose corners all have w > 0 and all lie
 * outside one plane lies entirely outside that plane. A corner with w <= 0 clears every plane (conservative).
 * Row-vector products as is_point_visible / TEST_POINT_VISIBILITY: x_c = m[0][0] x + m[1][0] y + m[2][0] z + m[3][0].
 * Returns 1 when the box is culled, 0 when it is kept. */
#ifndef PM_MODELCULL_H
#define PM_MODELCULL_H

static inline int pm_box_culled(const float m[4][4], float cx, float cy, float cz, float hx, float hy, float hz, float wsCullX) {
    int allBehind = 1;
    int outL = 1, outR = 1, outB = 1, outT = 1, outN = 1;
    int i;

    for (i = 0; i < 8; i++) {
        float x = cx + ((i & 1) ? hx : -hx);
        float y = cy + ((i & 2) ? hy : -hy);
        float z = cz + ((i & 4) ? hz : -hz);
        float px = m[0][0] * x + m[1][0] * y + m[2][0] * z + m[3][0];
        float py = m[0][1] * x + m[1][1] * y + m[2][1] * z + m[3][1];
        float pz = m[0][2] * x + m[1][2] * y + m[2][2] * z + m[3][2];
        float pw = m[0][3] * x + m[1][3] * y + m[2][3] * z + m[3][3];

        if (pw <= 0.0f) {
            /* behind the eye: not outside any plane */
            outL = outR = outB = outT = outN = 0;
            continue;
        }
        allBehind = 0;
        if (px >= -wsCullX * pw) outL = 0;
        if (px <= wsCullX * pw) outR = 0;
        if (py >= -pw) outB = 0;
        if (py <= pw) outT = 0;
        if (pz >= -pw) outN = 0;
    }
    return allBehind || outL || outR || outB || outT || outN;
}

#endif
