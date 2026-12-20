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
/* ORDER3: PMDL("recleak"): the record values against the walker globals at draw time, the count of differing calls per 300 frames */
static unsigned rl_n, rl_d, rl_blk = 0xffffffffu;
void nd_msnap_recleak(void) {
    if (!PMDL("recleak")) return;
    const NdMSnap* s = ms_cur;
    unsigned d = 0;
    d |= memcmp(s->lt, lt, sizeof lt) != 0; d |= s->lt_n != lt_n; d |= memcmp(s->lk, lk, sizeof lk) != 0;
    d |= s->vp[0] != vp_sx || s->vp[1] != vp_sy || s->vp[2] != vp_tx || s->vp[3] != vp_ty;
    d |= (int)s->d_mode5 != comb_mode5; d |= (int)s->d_plan != plan_active; d |= s->d_vtx != cur_plan.vtx || s->d_vtxname != cur_plan.vtxname;
    rl_n++; rl_d += d != 0;
    if (pm_frame_n / 300u != rl_blk) { if (rl_blk != 0xffffffffu) pm_log_evt("recleak f%u n %u diff %u", pm_frame_n, rl_n, rl_d); rl_blk = pm_frame_n / 300u; rl_n = rl_d = 0; }
}
const NdTd* nd_msnap_td0(void) { return &ms_cur->b[0].td; }
const NdSnapBind* nd_msnap_bq(const uint32_t* q) { const NdMSnap* s = ms_of(q); return s ? s->b : ms_cur->b; } /* NC0C: the tile blocks of the record q that runs (nd_msnap_use comes later) */

