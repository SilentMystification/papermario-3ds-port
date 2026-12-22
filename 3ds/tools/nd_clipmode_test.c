/* nd_clipmode_test.c: CULL7 GPU user clip states (include/pm_clipmode.h, the Debug tab row GPU user clip). The table of the four states
 * returns the four data words of the plane d0 x + d1 y + d2 z + d3 w >= 0 and the clip enable. Checks: state 0 is the plane w >= 0 (the
 * data before the switch); state 1 clears the enable and the other states set it; state 2 (z 0.95) and state 3 (z 0.8) cut the near
 * plane z + w = 0 inside by 5 and 20 percent: a clip vertex with z / w = -0.97 is cut in state 2 and kept in state 0, and one with
 * z / w = -0.9 is cut in state 3 and kept in state 2. Names are the menu labels. */
#include <stdio.h>
#include <string.h>
#include "pm_clipmode.h"

static int bad;
static void fail(const char* what) { bad++; printf("FAIL %s\n", what); }
static int cut(const float d[4], float x, float y, float z, float w) { return d[0] * x + d[1] * y + d[2] * z + d[3] * w < 0.f; }

int main(void) {
    static const float want[4][4] = { { 0.f, 0.f, 0.f, 1.f }, { 0.f, 0.f, 0.f, 1.f }, { 0.f, 0.f, 1.f, 0.95f }, { 0.f, 0.f, 1.f, 0.8f } };
    static const int en[4] = { 1, 0, 1, 1 };
    static const char* nm[4] = { "Normal", "Off", "z 0.95", "z 0.8" };
    float d[4][4];
    for (int m = 0; m < PM_CLIP_NSTATES; m++) {
        pm_clip_data(m, d[m]);
        for (int i = 0; i < 4; i++) if (d[m][i] != want[m][i]) { fail("data word"); printf("  state %d word %d got %g\n", m, i, d[m][i]); }
        if (pm_clip_enable(m) != en[m]) { fail("clip enable"); printf("  state %d enable %d\n", m, pm_clip_enable(m)); }
        if (strcmp(pm_clip_name(m), nm[m]) != 0) { fail("label"); printf("  state %d label %s\n", m, pm_clip_name(m)); }
    }
    /* the off state sends no clip: the enable is the only input of the draw, so the data of state 1 is not used */
    if (pm_clip_enable(PM_CLIP_OFF) != 0) fail("off clears enable");
    /* the near plane of the game projection: z / w = -1 (pm_gpu.c:257). Vertices at z / w = -0.97 and -0.9 (w > 0) */
    if (!cut(d[2], 0.f, 0.f, -0.97f, 1.f)) fail("state 2 cuts z/w -0.97");
    if (cut(d[0], 0.f, 0.f, -0.97f, 1.f)) fail("state 0 keeps z/w -0.97 (w > 0)");
    if (!cut(d[3], 0.f, 0.f, -0.9f, 1.f)) fail("state 3 cuts z/w -0.9");
    if (cut(d[2], 0.f, 0.f, -0.9f, 1.f)) fail("state 2 keeps z/w -0.9");
    /* a point well inside the view is kept by every state */
    for (int m = 0; m < PM_CLIP_NSTATES; m++) if (cut(d[m], 0.3f, -0.2f, 0.5f, 1.f)) fail("interior point cut");
    if (bad) { printf("clipmode FAIL %d\n", bad); return 1; }
    printf("clipmode OK\n");
    return 0;
}
