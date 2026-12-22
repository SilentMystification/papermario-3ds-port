/* nd_r11_test.c: host test of the pre list state (nd_r11_state) for the kkj_27 candle flame list (FIREFX5).
 * The list is the candle custom gfx unit list (ndnu_kkj_27_setup_gfx_candle_lights, nd_gfx_tab.c:75012) after its first pair: a TEXTURE op,
 * 7 OMH, PRIM, ENV, COMB, OML, 2 GEOM. The walker must accept it (return 1), keep the 10 mode ops (7 OMH, 1 OML, 2 GEOM), the combine word
 * and the geometry ops. Run with no argument: prints "firefx5 r11 ok nmo 10" and exits 0. Run with "seed": the copy of nd_model.c with the
 * TEXTURE case removed must refuse the list (return 0), prints "firefx5 seeded fault seen" and exits 0, else "firefx5 seeded fault not seen" and exits 1. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "ultra64.h"
#include "variables.h"
#include "pm_port.h"
#include "gbi_custom.h"
#include "nd.h"
#include "nd_api.h"
#include "nd_gtab.h"
#include "nd_cmd.h"
#include "nd_gbi.h"
#include "nd_geo.h"
#include "nd_ds.h"

extern int nd_r11_state(uint32_t addr, const uint32_t** nr, uint32_t* cw, int* has_cb, uint32_t* mo, unsigned* nmo);

/* link stubs (the host state of the geounit test, nd_geo_test.c:21-40) */
Gfx* gMainGfxPos;
s32 gCurrentDisplayContextIndex;
const NdNDev* const nd_rm_dev[0x3d];
int is_host(u32 p) { (void)p; return 0; }
char __end__[1];
u8 gMapShapeData[1];
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }
void pm_log_evt(const char* fmt, ...) { (void)fmt; }
void pm_fatal_stop(const char* msg) { (void)msg; }
int pm_debug_has(const char* name) { (void)name; return 0; }
unsigned pm_dbg_gen;
int pm_interp_repl;
const float (*pm_interp_find(const void* m))[4] { (void)m; return 0; }
uint32_t f32tof24(float f) { (void)f; return 0; }
void nd_walk_rec_model(const Gfx* q) { (void)q; }
void nd_walk_spr(const Gfx* q) { (void)q; }
void nd_walk_ent(const Gfx* q, unsigned words) { (void)q; (void)words; }
void nd_texrect_run(const uint32_t* p) { (void)p; }
uint32_t nd_mkey_a(const uint32_t* rec) { (void)rec; return 0; }

static uint32_t candle_range[2 + 2 * 14 + 2 + 1] = {
    NDC_HDR(NDC_NAPI, 14, 0), 0 /* nd_call_run, set in main */,
    0x2a000001u, 0xffffffffu, 0x20000214u, 0x100000u, 0x20000113u, 0x80000u, 0x20000211u, 0x0u,
    0x20000110u, 0x0u, 0x2000020eu, 0x0u, 0x2000020cu, 0x2000u, 0x20000309u, 0xc00u,
    0x23000000u, 0x4b1f13ffu, 0x24000000u, 0xff764d00u, 0x2d10e5e0u, 0x230b1d52u, 0x21001d03u, 0x0c184b50u,
    0x22fdffffu, 0x0u, 0x22ffffffu, 0x200404u,
    NDC_HDR(NDC_END, 0, 0), 0,
};

int main(int argc, char** argv) {
    const int seed = argc > 1 && strcmp(argv[1], "seed") == 0;
    const uint32_t* nr = NULL; uint32_t cw[2] = {0, 0}, mo[24]; int hcb = 0; unsigned nmo = 0;
    memset(mo, 0, sizeof mo);
    candle_range[1] = (uint32_t)(uintptr_t)nd_call_run;
    const int r = nd_r11_state((uint32_t)(uintptr_t)candle_range, &nr, cw, &hcb, mo, &nmo);
    if (seed) {
        if (r == 0) { printf("firefx5 seeded fault seen\n"); return 0; }
        printf("firefx5 seeded fault not seen\n"); return 1;
    }
    if (r == 1 && nmo == 10u && hcb == 1 && cw[1] == 0x230b1d52u && mo[16] == 0x22fdffffu && mo[18] == 0x22ffffffu) {
        printf("firefx5 r11 ok nmo %u\n", nmo); return 0;
    }
    printf("firefx5 FAIL r %d nmo %u hcb %d cw1 %08x mo16 %08x mo18 %08x\n", r, nmo, hcb, cw[1], mo[16], mo[18]);
    return 1;
}
