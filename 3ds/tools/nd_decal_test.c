/* nd_decal_test.c: SEAM2 host math for the decal depth bias. Pure double math, no game code.
 * Projection: GL perspective, near 8, far 16384 (cam_main.c:317-318, guPerspectiveF). Window depth
 * d = (z_ndc + 1) / 2 in [0, 1] (the 24-bit depth buffer; the PICA depth map scale -1 and offset maps
 * the NDC z linearly, nd_tmpl.c:370-371). A depth-map offset o adds o to d (R_DM_OFFSET).
 * Question: which world-space shift in eye z equals an offset o at eye depth z.
 * Closed form: dd/dz = f n / ((f - n) z^2), so dz = o (f - n) z^2 / (f n). The program checks
 * this against a bisection on the projection, prints the table, and checks the fault facts:
 *   F1: the exact closed form z' = z / (1 - 2 o z / B) and the bisection agree to 1e-9 relative at z 20..2000 (exit 1 on a miss).
 *       The linear slope o (f-n) z^2/(f n) is only the first term: it is 33% low at z 2000 for o 0.001 (printed).
 *   F2: with the bias 0.001 (decal_bias, pm_gpu.c:520) the world shift at z = 2000 is above 0.5 unit.
 *   F3: with ND_DECAL_EPS 0.003 (nd_tmpl.c:348 pass A) the world shift at z = 300 is above 0.5 unit.
 *   F4: the 24-bit depth step at z = 20 is below 0.01 unit (the depth buffer resolves a 0.5 unit shift).
 * SEAM_SEED=1 sets the projection far plane to 16383 in the check only: F1 must then fail (a seeded fault).
 * Build: gcc -m32 -Wall -Wextra -Werror -o ndd 3ds/tools/nd_decal_test.c -lm
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define NEAR_Z 8.0
#define FAR_Z 16384.0
#define DECAL_BIAS 0.001 /* OLD pm_gpu.c decal_bias() */
#define DECAL_EPS 0.003  /* OLD nd.h ND_DECAL_EPS, pass A offset */
#define NEW_BIAS 0.0000008 /* SEAM3: nd.h ND_DECAL_BIAS and ND_DECAL_EPS (must equal the header) */

static double window_depth(double z, double f) {
    double n = NEAR_Z;
    double zn = (f + n) / (f - n) - 2.0 * f * n / ((f - n) * z);
    return (zn + 1.0) / 2.0;
}

/* eye depth z' with window_depth(z') = window_depth(z) + o, by bisection on [z, 1e6] */
static double shifted_depth(double z, double o, double f) {
    double target = window_depth(z, f) + o;
    double lo = z, hi = 1e6;
    for (int i = 0; i < 200; i++) {
        double mid = 0.5 * (lo + hi);
        if (window_depth(mid, f) < target) lo = mid; else hi = mid;
    }
    return 0.5 * (lo + hi);
}

/* exact: window = (A - B / z) / 2 with B = 2 f n / (f - n), so z' = z / (1 - 2 o z / B). Linear only for small o z^2. */
static double closed_shift(double z, double o) {
    double b = 2.0 * FAR_Z * NEAR_Z / (FAR_Z - NEAR_Z);
    double zp = z / (1.0 - 2.0 * o * z / b);
    return zp - z;
}
/* linear slope: dz = o (f - n) z^2 / (f n), the first term of the expansion (for the notes) */
static double linear_shift(double z, double o) { return o * (FAR_Z - NEAR_Z) * z * z / (FAR_Z * NEAR_Z); }

static double lsb_world(double z) { /* one step of the 24-bit depth buffer, in eye units */
    return linear_shift(z, 1.0 / 16777216.0);
}

int main(void) {
    static const double zs[] = { 20, 50, 100, 150, 300, 600, 1000, 2000 };
    int fail = 0;
    double f = FAR_Z;
    if (getenv("SEAM_SEED") && atoi(getenv("SEAM_SEED")) == 1) f = FAR_Z - 1.0; /* seeded fault: wrong far plane in the check */
    printf("z        shift(0.001) bisect     closed        shift(0.003) closed       lsb24\n");
    for (unsigned i = 0; i < sizeof zs / sizeof zs[0]; i++) {
        double z = zs[i];
        double bis1 = shifted_depth(z, DECAL_BIAS, f) - z;
        double cl1 = closed_shift(z, DECAL_BIAS);
        double lin = linear_shift(z, DECAL_BIAS);
        double cl3 = closed_shift(z, DECAL_EPS);
        printf("%-8.0f %-12.6f %-12.6f %-13.6f %-17.6f %-13.6f %-12.9f\n", z, bis1, linear_shift(z, DECAL_BIAS), cl1, cl3, cl3, lsb_world(z));
        double rel = fabs(bis1 - cl1) / cl1;
        if (rel > 1e-9) { printf("F1 FAIL z=%g rel=%g\n", z, rel); fail = 1; }
        if (fabs(lin - cl1) / cl1 > 0.5 && z >= 1000) { printf("F5 linear-vs-exact z=%g\n", z); }
        (void)lin;
    }
    if (closed_shift(2000, DECAL_BIAS) <= 0.5) { printf("F2 FAIL: bias 0.001 at z=2000 is not above 0.5 unit\n"); fail = 1; }
    if (closed_shift(300, DECAL_EPS) <= 0.5) { printf("F3 FAIL: eps 0.003 at z=300 is not above 0.5 unit\n"); fail = 1; }
    if (lsb_world(20) >= 0.01) { printf("F4 FAIL: 24-bit step at z=20 is not below 0.01 unit\n"); fail = 1; }
    /* SEAM3: new constant. W1: world shift under 0.5 at z 20..2000 for bias and eps. W2: the shift is above the raster tolerance
     * (4 steps) so a coplanar decal passes. W3: a surface 2 units in front of the wall (door offset) is more than the shift at z 2000,
     * so the decal stays hidden behind it (ordering). W4: float24 (16 bit mantissa) keeps the offset within 2^-16 relative. */
    printf("SEAM3 new bias %.9g (%.1f steps)\nz        old shift    new shift    new/step\n", NEW_BIAS, NEW_BIAS * 16777216.0);
    for (unsigned i = 0; i < sizeof zs / sizeof zs[0]; i++) {
        double z = zs[i], nw = closed_shift(z, NEW_BIAS);
        printf("%-8.0f %-12.6f %-12.6f %-8.1f\n", z, closed_shift(z, DECAL_BIAS), nw, nw / lsb_world(z));
        if (nw >= 0.5) { printf("W1 FAIL z=%g shift %g\n", z, nw); fail = 1; }
        if (nw < 4.0 * lsb_world(z)) { printf("W2 FAIL z=%g\n", z); fail = 1; }
        if (nw >= 2.0) { printf("W3 FAIL z=%g\n", z); fail = 1; }
    }
    { int e; double m = frexp(NEW_BIAS, &e); double q = ldexp(floor(ldexp(m, 17) + 0.5), e - 17); /* 1 hidden + 16 mantissa bits */
      if (fabs(q - NEW_BIAS) / NEW_BIAS > 1.0 / 65536.0 || e < -62) { printf("W4 FAIL\n"); fail = 1; } }
    printf("nd_decal_test %s\n", fail ? "FAIL" : "OK");
    return fail;
}
