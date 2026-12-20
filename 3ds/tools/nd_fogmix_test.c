/* nd_fogmix_test.c: FOGMIX1 host test. The fog factor of a model draw (the vertex alpha that the fog shade alpha mix reads, nd_tmpl.c)
 * follows the switch the caller gives nd_gv_params (NdGvIn.fogmix), and nothing else. A model record with mix kind 2 gets the fog factor
 * (fogu, cm[3] = 1, ca[3] = 0); a draw without the switch gets none. The routing of that switch (pm_gbi_gv_at, nd_model_draw, the
 * sprite build) is checked by the text checks of 3ds/tests/host.d/fogmix1.sh.
 * Prints `fogmix ok 3` and exit 0, or FAIL lines and exit 1. */
#include <stdio.h>
#include <string.h>
#include "nd.h"

static int bad;
static void fail(const char* what) { printf("FAIL %s\n", what); bad = 1; }

static void gin(NdGvIn* in) {
    memset(in, 0, sizeof *in);
    in->fog = 1; in->tw = 64; in->th = 64;
    in->vp[0] = 1.f; in->vp[1] = 1.f;
    in->fog_fm = 1000; in->fog_fo = 990;
}

int main(void) {
    NdGvIn in; NdGvP o;

    /* A: the record mix kind 2 (fogmix 1, zc ok): the fog factor is the alpha */
    gin(&in); in.fogmix = 1; in.zc_ok = 1; in.za = 2.f; in.zb = 0.5f;
    memset(&o, 0, sizeof o);
    nd_gv_params(&in, &o);
    if (!o.fxon) fail("A fxon");
    if (o.cm[3] != 1.f || o.ca[3] != 0.f) fail("A cm3 ca3");
    if (o.fx.fogu[0] != (float)in.fog_fm / in.za) fail("A fogu0");
    if (o.fx.lflag[2] != 1.f) fail("A lflag2");

    /* B: no switch (record mix kind 0 or 1): no fog factor, the alpha is not replaced */
    gin(&in); in.fogmix = 0; in.zc_ok = 1; in.za = 2.f; in.zb = 0.5f;
    memset(&o, 0, sizeof o);
    nd_gv_params(&in, &o);
    if (o.fxon) fail("B fxon");
    if (o.fx.lflag[2] != 0.f) fail("B lflag2");

    /* C: the switch with no GPU fog factor (zc not ok): the caller refuses this draw; nd_gv_params gives none */
    gin(&in); in.fogmix = 1; in.zc_ok = 0;
    memset(&o, 0, sizeof o);
    nd_gv_params(&in, &o);
    if (o.fxon) fail("C fxon");

    if (bad) return 1;
    printf("fogmix ok 3\n");
    return 0;
}
