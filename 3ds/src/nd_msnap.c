/* nd_msnap.c: the model snap, core 1 record and core 0 compare (NREC1A). Log lines: `msnap f<frame> cmp ...` (per 100 frames) and `msnap bad ...`. */
#include <stdint.h>
#include <string.h>
#include <stddef.h>
#include "ultra64.h"
#include "nd.h"
#include "nd_ds.h"
#include "nd_api.h"
#include "nd_snap.h"
#include "nd_msnap.h"
#include "nd_msnapw.h"
#include "nd_int.h"
#include "pm_port.h"
extern int plan_active, comb_mode5; extern PmPlan cur_plan; extern NdLight lt[9]; extern unsigned lt_n; extern int8_t lk[2][3]; extern float vp_sx, vp_sy, vp_tx, vp_ty; extern NdBo nd_bo; /* ORDER2: the walker light table, viewport and tile origin read at the caller */ const NdCombOut* nd_snap_dec(void); /* MSNAP2: the decision without a snap */

extern unsigned pm_frame_n;
static uint32_t ms_pre[5]; void nd_msnap_pre(const NdDs* s) { ms_pre[0] = s->w.omode_h; ms_pre[1] = s->w.omode_l; ms_pre[2] = s->w.om_kh; ms_pre[3] = s->w.om_kl; ms_pre[4] = s->w.geom; } /* NAT2C */

/* core 1: the snap follows the record in its chunk; flag bit 0 of the record header arg only when it does. */
void nd_msnap_rec(uint32_t* p, unsigned units) {
    NdMSnap* m = (NdMSnap*)(p + 2u + 2u * units + 2u);
    nd_msnap_take(&nd_ds, m);
    { const NdCombOut* o = nd_snap_dec(); m->d_plan = (uint32_t)o->plan_on; m->d_mode5 = (uint32_t)o->mode5; m->d_vtx = o->plan.vtx; m->d_vtxname = o->plan.vtxname; m->d_t1 = o->plan.uses_tex1; } /* NAT2K */
    m->d_primz = nd_ds.w.prim_z; /* NAT4H */ m->d_fogf = ND_FOGPK(nd_ds.fog_fm, nd_ds.fog_fo); m->d_texon = (uint32_t)nd_ds.w.tex_on; /* NC0V */
    m->k_omh = ms_pre[0]; m->k_oml = ms_pre[1]; m->k_kh = ms_pre[2]; m->k_kl = ms_pre[3]; m->k_geom = ms_pre[4]; /* NAT2C */
    p[0] |= 1u; /* NREC1B: nd_rec_model reserved the room */
}

static unsigned ms_nos; static __attribute__((cold, noinline)) void ms_none(void) { if (ms_nos++ < 4u) pm_log_e("msnap: model record with no snap f%u", pm_frame_n); } /* DUPMS */
static NdMSnap ms_wk; static const NdMSnap* ms_cur = &ms_wk; /* NREC1B: the snap of the record that runs now */
static const NdMSnap* ms_of(const uint32_t* q) { const uint32_t h = q[-2]; const NdMSnap* s = (const NdMSnap*)(q + 2u * ((h >> 16) & 0xffu) + 2u); return ((h & 1u) && s->magic == ND_MSNAP_MAGIC) ? s : NULL; }
const uint32_t* nd_msnap_key(const uint32_t* q) { const NdMSnap* s = ms_of(q); return s ? &s->k_omh : NULL; } /* NAT2C */
const uint32_t* nd_msnap_rw(const uint32_t* q) { const NdMSnap* s = ms_of(q); return s ? &s->magic : NULL; } /* PERF3: the snap words of record q, NULL when none */
void nd_msnap_dec(const uint32_t* q) { const NdMSnap* s = ms_of(q); if (!s) return; plan_active = (int)s->d_plan; comb_mode5 = (int)s->d_mode5; cur_plan.vtx = s->d_vtx; cur_plan.vtxname = (unsigned char)s->d_vtxname; cur_plan.uses_tex1 = (unsigned char)s->d_t1; /* NAT2K; NAT4H */ }
void nd_msnap_use(const uint32_t* q) { const NdMSnap* s = ms_of(q); if (!s) { ms_none(); return; } ms_cur = s; } /* DUPMS: nd_rec_model writes every snap */
const uint32_t* nd_msnap_w(void) { return &ms_cur->magic; }
_Static_assert(offsetof(NdMSnap, d_primz) == MSW_PRIMZ * 4u, "MSW_PRIMZ"); /* NWS4C */
void nd_msnap_gvc(NdGvC* c) { /* ORDER3: every input is the record (ms_cur); the walker is read only for the tile origin nd_bo (handback item 1) */
    c->w0 = ms_cur->cw0; c->w1 = ms_cur->cw1; c->env = ms_cur->envc; c->oml = ms_cur->oml; c->primz = ms_cur->d_primz; c->use_t1 = nd_cw_t1only(ms_cur->cw0, ms_cur->cw1); c->dual_on = (int)ms_cur->d_dual; c->fogf = ms_cur->d_fogf; c->tex_on = (int)ms_cur->d_texon; c->fogmix = 0; /* FOGMIX1: set by the caller from the record mix (nd_model_draw) */
    c->comb5 = (int)ms_cur->d_mode5; c->plan_active = (int)ms_cur->d_plan; c->plan_vtx = ms_cur->d_vtx; c->plan_vtxname = (unsigned char)ms_cur->d_vtxname; /* ORDER2/ORDER3: the plan decision words of the record (nd_msnap_dec sets the walker from the same words) */
    c->vp[0] = ms_cur->vp[0]; c->vp[1] = ms_cur->vp[1]; c->vp[2] = ms_cur->vp[2]; c->vp[3] = ms_cur->vp[3]; /* ORDER3 */
    c->tile_x0 = nd_bo.x0; c->tile_y0 = nd_bo.y0; c->tile_fx = nd_bo.fx; c->tile_fy = nd_bo.fy; /* HANDBACK ORDER3 item 1: nd_bo is written at draw time (nd_tex_set.c, nd_direct.c:108), not at record */
    { const int st = c->use_t1 ? 1 : 0; c->shs = (int)ms_cur->b[st].shift[0]; c->sht = (int)ms_cur->b[st].shift[1]; } /* ORDER3: the record's own tile blocks (the walker ND_BSH read is gone) */
    c->lt = ms_cur->lt; c->lt_n = ms_cur->lt_n; c->lk = ms_cur->lk; /* ORDER3 */
} /* NC0V; NWS4C: the record's snap; dual_on has no model snap word: the applied snap */
/* ORDER4: PMDL("recleak") counts per field, per 300 frames. Model path: the record against the walker at draw time (bo: drift of nd_bo since the last model draw, the record has no tile origin word). Applied path (nd_apw_gvc): drift of every walker field since the last applied draw. */
enum { RL_LT, RL_LTN, RL_LK, RL_VP, RL_M5, RL_PLAN, RL_VTX, RL_BO, RL_NF };
static const char* const rl_nm[RL_NF] = { "lt", "ltn", "lk", "vp", "m5", "plan", "vtx", "bo" };
typedef struct { NdLight lt[9]; unsigned lt_n; int8_t lk[2][3]; float vp[4]; int m5, pa; unsigned vtx; unsigned char vtn; NdBo bo; } RlW;
static void rl_now(RlW* w) { memcpy(w->lt, lt, sizeof lt); w->lt_n = lt_n; memcpy(w->lk, lk, sizeof lk); w->vp[0] = vp_sx; w->vp[1] = vp_sy; w->vp[2] = vp_tx; w->vp[3] = vp_ty; w->m5 = comb_mode5; w->pa = plan_active; w->vtx = cur_plan.vtx; w->vtn = cur_plan.vtxname; w->bo = nd_bo; }
/* bit k set when field k differs between a and b (the bo bit compares the tile origin only) */
static unsigned rl_cmp(const RlW* a, const RlW* b) {
    unsigned d = 0;
    if (memcmp(a->lt, b->lt, sizeof a->lt)) d |= 1u << RL_LT;
    if (a->lt_n != b->lt_n) d |= 1u << RL_LTN;
    if (memcmp(a->lk, b->lk, sizeof a->lk)) d |= 1u << RL_LK;
    if (a->vp[0] != b->vp[0] || a->vp[1] != b->vp[1] || a->vp[2] != b->vp[2] || a->vp[3] != b->vp[3]) d |= 1u << RL_VP;
    if (a->m5 != b->m5) d |= 1u << RL_M5;
    if (a->pa != b->pa) d |= 1u << RL_PLAN;
    if (a->vtx != b->vtx || a->vtn != b->vtn) d |= 1u << RL_VTX;
    if (a->bo.x0 != b->bo.x0 || a->bo.y0 != b->bo.y0 || a->bo.fx != b->bo.fx || a->bo.fy != b->bo.fy) d |= 1u << RL_BO;
    return d;
}
static unsigned rl_n, rl_d, rl_f[RL_NF], rl_blk = 0xffffffffu; static RlW rl_last_m; static int rl_have_m;
static unsigned ra_n, ra_d, ra_f[RL_NF], ra_blk = 0xffffffffu; static RlW ra_last; static int ra_have;
static void rl_print(const char* tag, unsigned n, unsigned d, const unsigned* f) {
    pm_log_evt("%s f%u n %u diff %u | lt %u ltn %u lk %u vp %u m5 %u plan %u vtx %u bo %u", tag, pm_frame_n, n, d, f[RL_LT], f[RL_LTN], f[RL_LK], f[RL_VP], f[RL_M5], f[RL_PLAN], f[RL_VTX], f[RL_BO]);
}
void nd_msnap_recleak(void) {
    if (!PMDL("recleak")) return;
    const NdMSnap* s = ms_cur;
    RlW now, rec;
    rl_now(&now);
    memcpy(rec.lt, s->lt, sizeof rec.lt); rec.lt_n = s->lt_n; memcpy(rec.lk, s->lk, sizeof rec.lk);
    rec.vp[0] = s->vp[0]; rec.vp[1] = s->vp[1]; rec.vp[2] = s->vp[2]; rec.vp[3] = s->vp[3];
    rec.m5 = (int)s->d_mode5; rec.pa = (int)s->d_plan; rec.vtx = s->d_vtx; rec.vtn = (unsigned char)s->d_vtxname; rec.bo = now.bo;
    unsigned d = rl_cmp(&rec, &now) & ~(1u << RL_BO);
    unsigned db = rl_have_m ? rl_cmp(&now, &rl_last_m) : 0u; /* bo drift: the bit of rl_cmp against the last model draw */
    rl_last_m = now; rl_have_m = 1;
    rl_n++; rl_d += d != 0;
    for (int k = 0; k < RL_NF; k++) { rl_f[k] += (d >> k) & 1u; }
    rl_f[RL_BO] += (db >> RL_BO) & 1u;
    if (pm_frame_n / 300u != rl_blk) { if (rl_blk != 0xffffffffu) rl_print("recleak", rl_n, rl_d, rl_f); rl_blk = pm_frame_n / 300u; rl_n = rl_d = 0; memset(rl_f, 0, sizeof rl_f); }
}
/* ORDER4: applied path. nd_apw_gvc has no record words for lt, vp, plan, nd_bo: count drift per field against the last applied draw. */
void nd_msnap_apwleak(void) {
    if (!PMDL("recleak")) return;
    RlW now; rl_now(&now);
    unsigned d = ra_have ? rl_cmp(&now, &ra_last) : 0u;
    ra_last = now; ra_have = 1;
    ra_n++; ra_d += d != 0;
    for (int k = 0; k < RL_NF; k++) ra_f[k] += (d >> k) & 1u;
    if (pm_frame_n / 300u != ra_blk) { if (ra_blk != 0xffffffffu) rl_print("apwleak", ra_n, ra_d, ra_f); ra_blk = pm_frame_n / 300u; ra_n = ra_d = 0; memset(ra_f, 0, sizeof ra_f); }
}
const NdTd* nd_msnap_td0(void) { return &ms_cur->b[0].td; }
const NdSnapBind* nd_msnap_bq(const uint32_t* q) { const NdMSnap* s = ms_of(q); return s ? s->b : ms_cur->b; } /* NC0C: the tile blocks of the record q that runs (nd_msnap_use comes later) */

