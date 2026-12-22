/* nd_cullbox.h: the group box test of the static lists (nd_shape.c dlc_box_out), in a header so the host test
 * (3ds/tools/nd_kview_test.c) runs the same code as the game.
 *
 * A group is out of a view when every corner of its box is outside one clip plane of that view: x + w < 0, x - w > 0,
 * y + w < 0, y - w > 0 or z - w > 0 (clip position p = v x m, row vector, p[a] = sum_q v[q] m[q][a] + m[3][a]).
 *
 * INTERPB1 (docs/handoff/plan_interp.md): an L frame draws each list twice. L is the interpolated view (combined),
 * K is the key view (combined_k) with the same command words and the same group ranges. A group is out only when it
 * is out under both views: nd_box_out_view. With tw 0 (no K copy) it is nd_box_out under L alone, as before. */
#ifndef ND_CULLBOX_H
#define ND_CULLBOX_H

/* one plane: the box is outside a + bw * w + kc (a coordinate, bw the w factor, kc a constant; outside means < 0 when pos, else > 0), by the margin */
static inline int box_plane_out(const float* lo, const float* hi, const float (*m)[4], int a, float bw, float kc, int pos) {
    float k = m[3][a] + bw * m[3][3] + kc, mn = k, mx = k, mag = k < 0 ? -k : k;
    for (int q = 0; q < 3; q++) {
        float c = m[q][a] + bw * m[q][3], x = c * lo[q], y = c * hi[q];
        if (x < y) { mn += x; mx += y; } else { mn += y; mx += x; }
        mag += (x < 0 ? -x : x) > (y < 0 ? -y : y) ? (x < 0 ? -x : x) : (y < 0 ? -y : y);
    }
    float eps = mag * 1e-5f + 1e-3f;
    return pos ? mx < -eps : mn > eps;
}
/* coordinate, sign of w: x + w < 0, x - w > 0, y + w < 0, y - w > 0, z - w > 0 */
static const struct { signed char a, b; } dlc_pl[5] = { { 0, 1 }, { 0, -1 }, { 1, 1 }, { 1, -1 }, { 2, -1 } };
/* HC8 step 4: the stereo two-eye test (sx set) is cold: its own function, the same planes and eps rule as the mono loop. */
static __attribute__((noinline, cold, unused)) int dlc_box_out_stereo(const float lo[3], const float hi[3], const float (*m)[4], float ce, float cc) {
    int out = 0;
    for (int p = 0; p < 5; p++) {
        const float b = (float)dlc_pl[p].b;
        int o = dlc_pl[p].a == 0 ? box_plane_out(lo, hi, m, 0, b + ce, -cc, dlc_pl[p].b > 0) && box_plane_out(lo, hi, m, 0, b - ce, cc, dlc_pl[p].b > 0)
                                 : box_plane_out(lo, hi, m, dlc_pl[p].a, b, 0.f, dlc_pl[p].b > 0);
        if (o) out = 1;
    }
    return out;
}
/* 1 when the box is out of the view m (any of the five planes). ce, cc: the stereo eye shift and its constant (0 in a mono frame). */
static inline int nd_box_out(const float lo[3], const float hi[3], const float (*m)[4], float ce, float cc) {
    const int sx = ce > 0.f && (m[0][3] != 0.f || m[1][3] != 0.f || m[2][3] != 0.f);
    if (sx) return dlc_box_out_stereo(lo, hi, m, ce, cc);
    int out = 0;
    for (int p = 0; p < 5; p++) {
        const float b = (float)dlc_pl[p].b;
        if (box_plane_out(lo, hi, m, dlc_pl[p].a, b, 0.f, dlc_pl[p].b > 0)) out = 1;
    }
    return out;
}
/* 1 when the box is out under both the L view (ml) and, with tw set, the K view (mk). */
static inline int nd_box_out_view(const float lo[3], const float hi[3], const float (*ml)[4], const float (*mk)[4], int tw, float ce, float cc) {
    if (!nd_box_out(lo, hi, ml, ce, cc)) return 0;
    return !tw || nd_box_out(lo, hi, mk, ce, cc);
}

/* CULL4: the debug switch pm_cull_off (pm_options.c). Off (0): the code as before. On (1): the ring reject mask is 0 (no triangle rejected on
 * the CPU) and no object box is out (the GPU culls). The callers pass pm_cull_off. */
static inline unsigned nd_rej_rm(unsigned rm, int cull_off) { return cull_off ? 0u : rm; }
static inline int nd_box_out_sw(const float lo[3], const float hi[3], const float (*m)[4], float ce, float cc, int cull_off) {
    return !cull_off && nd_box_out(lo, hi, m, ce, cc);
}
static inline int nd_box_out_view_sw(const float lo[3], const float hi[3], const float (*ml)[4], const float (*mk)[4], int tw, float ce, float cc, int cull_off) {
    return !cull_off && nd_box_out_view(lo, hi, ml, mk, tw, ce, cc);
}

/* INTERPB1 ring path: a triangle is rejected only when it is out under both views: the L bits (aL, bL, cL) and, with tw, the K bits. */
static inline int nd_tri_out_view(unsigned aL, unsigned bL, unsigned cL, unsigned aK, unsigned bK, unsigned cK, unsigned rm, int tw) {
    if (!((aL & bL & cL) & rm)) return 0;
    return !tw || (((aK & bK & cK) & rm) != 0);
}

/* WIND1: sign of det of the 3x3 part (rows 0..2, cols 0..2) of a game matrix (combined): a typical perspective rotation is -1 (P22 < 0),
 * a mirror (negative scale in the model) is +1. 1 when the determinant is 0 or positive. */
static inline int nd_det3_sign(const float m[4][4]) {
    float d = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    return d < 0.f ? -1 : 1;
}
/* WIND1: the winding sign of a draw: gvw (sign of det of the post matrix, pm_gpu.c gv_wind) times the game matrix sign. A typical game matrix
 * keeps gvw (the old rule); a mirrored one flips it, as the N64 screen-space cull does. */
static inline int nd_wind_eff(int gvw, const float m[4][4]) { return -gvw * nd_det3_sign(m); }

/* CULL5: the winding sign of the post matrix (pm_gpu.c gv_wind, GV1a): the sign of det of rows 0, 1, 3 and columns 0, 1, 3. */
static inline int nd_post_wind(const float p[4][4]) {
    const float* a = p[0];
    const float* b = p[1];
    const float* c = p[3];
    float d = a[0] * (b[1] * c[3] - b[3] * c[1]) - a[1] * (b[0] * c[3] - b[3] * c[0]) + a[3] * (b[0] * c[1] - b[1] * c[0]);
    return d < 0.f ? -1 : 1;
}
/* CULL5: 1 when the PICA cull mode of a draw is the CCW side (pm_gpu.c cullm_for): wind <= 0, the other side for ct 2 */
static inline int nd_cull_ccw(int wind, int ct) { int ccw = wind <= 0; if (ct == 2) ccw = !ccw; return ccw; }

#endif
