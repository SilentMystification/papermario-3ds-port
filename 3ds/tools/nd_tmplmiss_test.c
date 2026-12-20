/* KAMEKLAG: the plan cache (nd_tmpl_build) misses once per new key. Checks:
 *  (1) a recorded input list run twice: the first pass builds, the second pass adds 0 misses (nd_tmpl_misses);
 *  (2) dblend on a combine 8 key is a different key (a second template, its plan has a*a): the same words with dblend 0 do not hit it;
 *  (3) dblend on a key without combine 8 is the same key as dblend 0 (one template, one miss). */
#include <stdio.h>
#include <string.h>
#define _SHIFTL(v, s, w) (((unsigned)(v) & ((1u << (w)) - 1u)) << (s))
#define _SHIFTR(v, s, w) (((unsigned)(v) >> (s)) & ((1u << (w)) - 1u))
#include <PR/gbi.h>
#include "nd.h"
#include "nd_ds.h"
#include "nd_snap.h"
#include "pm_gpu.h"

int nd_tmpl_build(const NdTmplKey* k);
unsigned nd_tmpl_misses(void);

/* link stubs of the kamek3 test set (3ds/tools/nd_kamek3_test.c) */
void unpack8(unsigned c, float o[4]) { for (int i = 0; i < 4; i++) o[i] = (float)((c >> (24 - 8 * i)) & 255u) / 255.f; }
uint32_t f32tof24(float v) { (void)v; return 0; }
unsigned char D_800B32E0[0x800], D_800B3AE0[0x800];
unsigned char D_09000000_353BB0[0x400], D_09000400_353FB0[0x400];
unsigned pm_dbg_gen;
int pm_debug_has(const char* w) { (void)w; return 0; }
unsigned pm_ticks(void) { return 0; }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_tex_invalidate(const void* p, unsigned n) { (void)p; (void)n; }
void nd_rec_napi(NdNapiRun run, const void* rec, unsigned units) { (void)run; (void)rec; (void)units; }

static int bad;
#define NK 6
static NdTmplKey keys[NK + 2];

static void mk(NdTmplKey* k, uint32_t w0, uint32_t w1, int atest, int dblend, int combine) {
    memset(k, 0, sizeof *k);
    k->z = 1; k->zcmp = 1; k->zupd = 1; k->r_blend = 1;
    k->atest_on = (uint8_t)atest; k->aref = atest ? 8 : 0;
    k->combine = (uint8_t)combine; k->two = combine == 8; k->t1only = 0;
    k->w0 = combine == 8 ? w0 : 0; k->w1 = combine == 8 ? w1 : 0;
    k->dblend = (uint8_t)dblend;
}

unsigned nd_dec_misses(void);
void nd_comb_core(const NdCombIn* in, unsigned vprim, int mode5_prev, NdCombOut* out);
void nd_comb_tst(uint32_t w0, uint32_t w1, int use_t1, int box_folded, uint32_t t[16]);

int main(void) {
    Gfx kg = gsDPSetCombineLERP(TEXEL0, 0, TEXEL0, 0, 0, 0, 0, TEXEL0, ENVIRONMENT, PRIMITIVE, COMBINED, PRIMITIVE, COMBINED, 0, PRIMITIVE, 0);
    unsigned m0, m1, i, id[NK + 2];
    /* the recorded inputs: the Kamek combine with dblend 0 and 1, two alpha tests, plus a second combine */
    for (i = 0; i < NK; i++) mk(&keys[i], kg.words.w0, kg.words.w1, (int)(i & 1), (int)((i >> 1) & 1), 8);
    mk(&keys[NK], 0, 0, 0, 1, 1); /* not combine 8 with dblend 1: the same key as dblend 0 */
    mk(&keys[NK + 1], 0, 0, 0, 0, 1);
    m0 = nd_tmpl_misses();
    for (i = 0; i < NK + 2; i++) id[i] = (unsigned)nd_tmpl_build(&keys[i]);
    m1 = nd_tmpl_misses();
    printf("pass 1: misses %u\n", m1 - m0);
    if (m1 == m0) { printf("FAIL pass 1 built nothing\n"); bad++; }
    for (i = 0; i < NK + 2; i++) if ((int)id[i] < 0) { printf("FAIL key %u refused\n", i); bad++; }
    /* (1) the same inputs again: no new key */
    m0 = nd_tmpl_misses();
    for (i = 0; i < NK + 2; i++) if (nd_tmpl_build(&keys[i]) != (int)id[i]) { printf("FAIL pass 2 id of key %u changed\n", i); bad++; }
    m1 = nd_tmpl_misses();
    printf("pass 2: misses %u\n", m1 - m0);
    if (m1 != m0) { printf("FAIL pass 2 rebuilt %u keys\n", m1 - m0); bad++; }
    /* (2) dblend 0 with the words of the dblend 1 key (atest 0, dblend 1 is key 2) is a new key */
    mk(&keys[NK + 2], kg.words.w0, kg.words.w1, 0, 0, 8);
    m0 = nd_tmpl_misses();
    if (nd_tmpl_build(&keys[NK + 2]) == (int)id[2]) { printf("FAIL dblend 0 hit the dblend 1 template\n"); bad++; }
    printf("dblend 0 after dblend 1: misses %u\n", nd_tmpl_misses() - m0);
    /* (3) dblend without combine 8: the same template as dblend 0 */
    if (id[NK] != id[NK + 1]) { printf("FAIL dblend on a non combine 8 key is a new template\n"); bad++; }
    /* (4) the decision table: dither and plain draws of one combine alternate; the second pass builds no decision */
    {
        NdCombIn in[2];
        NdCombOut o[2];
        unsigned d0, d1;
        for (i = 0; i < 2; i++) {
            memset(&in[i], 0, sizeof in[i]);
            in[i].w0 = kg.words.w0; in[i].w1 = kg.words.w1; in[i].omode_h = G_CYC_2CYCLE; in[i].comb_set = 1; in[i].tex_on = 1;
            in[i].prim = 0x80402010u; in[i].env = 0x00ff7f3fu; in[i].prim_lo8 = 0x40u; in[i].dblend = (int)i;
            nd_comb_tst(in[i].w0, in[i].w1, 0, 0, in[i].tst);
        }
        d0 = nd_dec_misses();
        for (int r = 0; r < 4; r++) for (i = 0; i < 2; i++) nd_comb_core(&in[i], 0u, 0, &o[i]);
        d1 = nd_dec_misses();
        printf("decisions pass 1: built %u\n", d1 - d0);
        d0 = nd_dec_misses();
        for (int r = 0; r < 4; r++) for (i = 0; i < 2; i++) { NdCombOut x; nd_comb_core(&in[i], 0u, 0, &x); if (x.dblend != o[i].dblend || x.use != o[i].use || x.plan_on != o[i].plan_on) { printf("FAIL decision %u differs on repeat\n", i); bad++; } }
        d1 = nd_dec_misses();
        printf("decisions pass 2: built %u\n", d1 - d0);
        if (d1 != d0) { printf("FAIL decision pass 2 built %u\n", d1 - d0); bad++; }
    }
    printf("nd_tmplmiss bad %d\n", bad);
    return bad ? 1 : 0;
}
