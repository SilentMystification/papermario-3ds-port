/* nd_stateleak_test.c: STATELEAK host test. A draw reads no state of an earlier unrelated draw.
 * B: the model snap keeps the dual_on of its own record (nd_msnap_take writes d_dual).
 * C: the sky restores the fog, blend, prim and env it changed (src/background.c, the STATELEAK-SV and STATELEAK-RS lines).
 * The script (3ds/tests/host.d/stateleak.sh) adds the text checks (E3 leg 4 cconst, B, D, D2, D3).
 * Prints `stateleak bc ok` and exit 0, or FAIL lines and exit 1. */
#include <stdio.h>
#include <string.h>
#include "nd_op.h"
#include "nd.h"
#include "nd_ops.h"
#include "nd_ds.h"
#include "nd_msnap.h"
#include "nd_nr.h"
#include "PR/mbi.h"
#include "PR/gbi.h"
int pm_debug_has(const char* name) { (void)name; return 0; }
int pm_interp_repl;
const float (*pm_interp_find(const void* m))[4] { (void)m; return 0; }
uint32_t f32tof24(float f) { (void)f; return 0; }
int nd_cw_t1only(uint32_t w0, uint32_t w1) { (void)w0; (void)w1; return 0; } /* test stub: the TEXEL1 rename is not read here */

static int fails;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL %s\n", msg); fails++; } } while (0)

/* B: the model snap carries the dual_on of its own record (nd_msnap_gvc reads d_dual; the text of nd_msnap.c is checked by the script) */
static void part_b(void) {
    NdDs ds;
    NdMSnap m;
    memset(&ds, 0, sizeof ds);
    ds.dual_on = 1;
    nd_msnap_take(&ds, &m);
    CHECK(m.d_dual == 1, "B: d_dual 1 for dual_on 1");
    ds.dual_on = 0;
    nd_msnap_take(&ds, &m);
    CHECK(m.d_dual == 0, "B: d_dual 0 for dual_on 0");
}

/* C: the sky state of nd_ds after the sky is the state before it */
#undef nd_nr
#define nd_nr(k, v) nd_ds_apply(&nd_ds, (k), (v))
void nd_sky_ds_get(uint32_t o[5]);
static void part_c(void) {
    const uint32_t pre_f = ND_NR_RGBA(10, 20, 30, 40), pre_b = ND_NR_RGBA(11, 21, 31, 41);
    const uint32_t pre_p = ND_NR_RGBA(50, 60, 70, 80), pre_e = ND_NR_RGBA(90, 100, 110, 120);
    const uint32_t lod_pre = 0x0102u;
    unsigned step;
    for (step = 0; step < 6; step++) {
        const int bg_mix = step < 3 ? 1 : 0, bg_remap = step < 3 ? 0 : 1;
        const unsigned a = (step % 3) == 0 ? 0u : (step % 3) == 1 ? 128u : 255u;
        NdMSnap m;
        int bgMix = bg_mix, bgRemap = bg_remap;
        memset(&nd_ds, 0, sizeof nd_ds);
        nd_ds_apply(&nd_ds, ND_FS_W0(ND_FS_FOG, 0u), pre_f);
        nd_ds_apply(&nd_ds, ND_FS_W0(ND_FS_BLEND, 0u), pre_b);
        nd_ds_apply(&nd_ds, ND_FS_W0(ND_FS_PRIM, lod_pre), pre_p);
        nd_ds_apply(&nd_ds, ND_FS_W0(ND_FS_ENV, 0u), pre_e);
        {
#include "sv.inc"
            if (bgMix) { nd_nr(ND_FS_W0(ND_FS_FOG, 0u), ND_NR_RGBA(a, a, a, 255u)); nd_nr(ND_FS_W0(ND_FS_BLEND, 0u), ND_NR_RGBA(a, a, a, 255u)); }
            if (bgRemap) { nd_nr(ND_FS_W0(ND_FS_PRIM, 0u), ND_NR_RGBA(0, 0, a, 255u)); nd_nr(ND_FS_W0(ND_FS_ENV, 0u), ND_NR_RGBA(a, 0, 0, 255u)); }
#include "rs.inc"
        }
        nd_msnap_take(&nd_ds, &m);
        CHECK(m.fogc == pre_f, "C: fog colour restored after the sky");
        CHECK(m.blendc == pre_b, "C: blend colour restored after the sky");
        CHECK(m.prim == pre_p && m.prim_lod == lod_pre, "C: prim restored after the sky");
        CHECK(m.envc == pre_e, "C: env restored after the sky");
    }
}

int main(void) {
    part_b();
    part_c();
    if (fails) return 1;
    printf("stateleak bc ok\n");
    return 0;
}
