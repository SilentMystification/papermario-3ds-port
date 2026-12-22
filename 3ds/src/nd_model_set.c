/* nd_model_set.c: the native draw of a model record (plan S3N-3c, MOVE-5 split from nd_model.c). Target only: it calls the
 * walker and the GPU (pm_gbi_gv_at, pm_gpu_*, pm_dlc_native_ranges). The state it fills (nat, nat_n, nat_rng, nat_nr, nat_geom)
 * stays in nd_model.c, the cache store reads it there. */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "ultra64.h"
#include "gbi_custom.h"
#include "nd_int.h"
#include "pm_gpu.h"
#include "nd.h"
#include "nd_msnapw.h"
#include "nd_ops.h"
#include "nd_culrep.h"
#include "pm_port.h"

extern NdNat nat[ND_NAT_MAX]; extern int nat_n; extern uint64_t nat_vm; extern int nat_vm_ok; extern int nat_nr; extern uint32_t nat_geom;

void pm_gbi_gv_at(unsigned tss, uint32_t geo, int tw, int th, NdGvP* o, const NdGvC* gc); /* NWS4C */
void pm_gpu_pcomp_native(float o[16], const float m[4][4]);
extern float pm_pal0_k[16]; extern float pm_nrm5_k[3][4]; extern int pm_tw_on; /* INTERPB2: the K twins of the last pcomp_native and of the last model_draw normal rows (the L walk) */
void pm_gpu_native_submit_draw(NdDraw* d, const uint16_t* sd, unsigned nidx, int tex);
void pm_gpu_flush(void);
void nd_msnap_recleak(void); /* ORDER3 */

/* CULL9 task 1: PMDL("culrep"). One line per draw that has a drop, a fix, a mismatch or a texture miss; one summary line per 60 frames. */
extern int nd_mtx_ist; extern int nd_mdl_cur_slot; int nd_mdl_cur_slot = -1; /* CULL9: slot of the model draw (set in model_draw) */
static void nd_culrep_draw(const uint32_t* rec, const NdMCtx* c0, const void* list, int nr, const NdRng* rng, unsigned sf0, unsigned rf0, unsigned rg0, unsigned t0, unsigned t1, unsigned td0, int ip) {
    static CulRepSum sum; static unsigned sum_f = ~0u, serial;
    char lb[256]; const unsigned f = pm_frame_count();
    if (f % 60u == 0u && f != sum_f) { culrep_box_take(&sum.box_n, &sum.box_culled); { /* CULL9: the raw batch refusals of the window (deltas of the cumulative nraw_why 1 and 2) */
        extern void pm_gpu_nraw_why(unsigned* o); unsigned nw[10]; static unsigned nw0[10];
        pm_gpu_nraw_why(nw); sum.raw_a = nw[1] - nw0[1]; sum.raw_z = nw[2] - nw0[2]; nw0[1] = nw[1]; nw0[2] = nw[2]; } if (sum_f != ~0u && culrep_sum_line(lb, sizeof lb, f, &sum)) pm_log_w("%s", lb); memset(&sum, 0, sizeof sum); sum_f = f; }
    CulRepModel m; memset(&m, 0, sizeof m);
    m.serial = ++serial; m.id = (uint32_t)(uintptr_t)rec; m.grp = nr > 0 ? (unsigned)nr : 0u;
    m.listed = culrep_raw_tris((const uint32_t*)list);
    for (int r = 0; r < nr; r++) m.emitted += rng[r].nidx / 3u;
    m.drop_none = tri_drop[0] - t0; m.drop_other = tri_drop[1] - t1; m.deadslot = tri_deadslot - td0;
    m.slotfix = dlc_c.slotfix - sf0; m.ringfail = dlc_c.ringfail - rf0; m.ringfull = gv_fb[GVR_RING] - rg0;
    m.interp = ip; /* the last G_MTX load before this draw (nd_mtx_ist): not per leaf */
    m.tex = c0->u0 != NULL && c0->u0->dim != 0; m.slot = nd_mdl_cur_slot; m.res = m.slot >= 0; m.pal = -1; /* OPEN: the palette id is not in the context */
    culrep_sum_add(&sum, &m);
    if (culrep_flag(&m) && culrep_model_line(lb, sizeof lb, f, &m)) pm_log_w("%s", lb);
}

int nd_model_draw(const uint32_t* rec, const NdMCtx* c0, const void* list, int emit) {
    static NdRng rng[512];
    float comb[4][4], pal0[16];
    const unsigned cr_sf0 = dlc_c.slotfix, cr_rf0 = dlc_c.ringfail, cr_rg0 = gv_fb[GVR_RING], cr_t0 = tri_drop[0], cr_t1 = tri_drop[1], cr_td0 = tri_deadslot; /* CULL9: the counter deltas of this draw */
    const int cr_ip = nd_mtx_ist;
    nat_n = 0; nd_nat_why = 0;
    nd_tmpl_pin(); /* FB-2: the template ids of this record stay valid until its draws are submitted */
    if (!c0->mode || !c0->mode->ok) return (nd_nat_why = 1, -1);
    nd_mtx_combine(comb);
    pm_gpu_pcomp_native(pal0, comb);
    const uint32_t entry = (c0->geom_base & c0->mode->gand) | c0->mode->gor;
    int nr = pm_dlc_native_ranges(list, entry, rng, 512u, nd_msnap_w()[MSW_OML], nd_msnap_w()[MSW_OMH]);
    if (nr < 0) return (nd_nat_why = nr == -2 ? 11 : 12, -1);
    nat_nr = nr <= ND_RAW_MAX ? nr : -1; nat_geom = entry;
    nat_vm = pm_dlc_vm; nat_vm_ok = pm_dlc_vm_ok;
    for (int r = 0; r < nr; r++) {
        NdMCtx c = *c0;
        NdGvP gv;
        if (c0->r_mix == 2 && (rng[r].geom & G_FOG) && !gv_fog_gpu_ok()) { nat_n = 0; return (nd_nat_why = 15, -1); } /* FOGMIX1: no GPU fog factor: the template would mix the fog colour at alpha 255 (black) */
        nd_msnap_recleak(); NdGvC gc; nd_msnap_gvc(&gc); gc.fogmix = c0->r_mix == 2; /* FOGMIX1: the record mix kind 2 is the fog switch (the template reads its vertex alpha) */ pm_gbi_gv_at(c0->tss, rng[r].geom, c0->tex_w, c0->tex_h, &gv, &gc); /* NWS4C */
        c.gv = &gv; c.rgb_scale = gv.boost ? 2 : 1; /* the walker sets rgb_scale from the boost of the batch (dlc_seg) */
        c.geom_at = rng[r].geom; c.geom_at_set = 1;
        NdDraw dd; NdMState ss;
        int rc = nd_model_state(rec, &c, &dd, &ss);
        if (rc != 1) { nat_n = 0; nd_nat_why = ss.why; return rc < 0 ? -2 : -1; }
        const int d2 = ss.k.pass == 2; /* S5-1: decal2, no merge (each range has its own pass A) */
        if (!d2 && nat_n && nat[nat_n - 1].d.tmpl == dd.tmpl && nat[nat_n - 1].sd + nat[nat_n - 1].nidx == rng[r].sd) { nat[nat_n - 1].nidx += rng[r].nidx; continue; }
        if (nat_n + (d2 ? 2 : 1) > ND_NAT_MAX) { nat_n = 0; return (nd_nat_why = 11, -1); }
        if (d2) { /* pass A: the stencil mark, no colour, no depth write */
            NdTmplKey ka = ss.k; ka.pass = 1;
            int ida = nd_tmpl_build(&ka);
            if (ida < 0) { nat_n = 0; return (nd_nat_why = 7, -1); }
            NdNat* a = &nat[nat_n++];
            memcpy(a->pal, pal0, sizeof pal0);
            a->d = dd; a->d.tmpl = ida; a->d.pal = (const float(*)[16])a->pal; a->d.npal = 1;
            if (pm_tw_on) { memcpy(a->pal_k, pm_pal0_k, sizeof a->pal_k); a->d.pal_k = (const float(*)[16])a->pal_k; a->d.nrm_k = (const float(*)[4])pm_nrm5_k; } else { a->d.pal_k = NULL; a->d.nrm_k = NULL; }
            a->s = ss; a->sd = rng[r].sd; a->nidx = rng[r].nidx; a->tk = ka;
            if (a->d.use5) a->d.p5 = &a->s.p5; /* PERF2: the pm5 block of this copy */
        }
        NdNat* n = &nat[nat_n++];
        memcpy(n->pal, pal0, sizeof pal0);
        dd.pal = (const float(*)[16])n->pal; dd.npal = 1;
        if (pm_tw_on) { memcpy(n->pal_k, pm_pal0_k, sizeof n->pal_k); dd.pal_k = (const float(*)[16])n->pal_k; dd.nrm_k = (const float(*)[4])pm_nrm5_k; } else { dd.pal_k = NULL; dd.nrm_k = NULL; } /* INTERPB2 */
        n->d = dd; n->s = ss; n->sd = rng[r].sd; n->nidx = rng[r].nidx; n->zp = 0; n->zn = 0.f; n->tk = ss.k;
        if (n->d.use5) n->d.p5 = &n->s.p5; /* PERF2: the pm5 block of this copy */
        if (ss.k.zmark) { /* S5-2 (a): zmark pass 2 after the pass 1 draw: the same triangles, constant depth zn * w (pal row 2 := zn * row 3 = z clip of the walker's b2.z), stencil EQUAL cleared */
            if (nat_n >= ND_NAT_MAX) { nat_n = 0; return (nd_nat_why = 11, -1); }
            NdTmplKey kb = ss.k; kb.pass = 3; kb.zmark = 0;
            int idb = nd_tmpl_build(&kb);
            if (idb < 0) { nat_n = 0; return (nd_nat_why = 7, -1); }
            NdNat* b = &nat[nat_n++];
            memcpy(b->pal, pal0, sizeof pal0);
            for (int i = 0; i < 4; i++) b->pal[8 + i] = c.zn * pal0[12 + i];
            b->d = dd; b->d.tmpl = idb; b->d.pal = (const float(*)[16])b->pal; b->d.npal = 1;
            if (pm_tw_on) { memcpy(b->pal_k, pm_pal0_k, sizeof b->pal_k); for (int i = 0; i < 4; i++) b->pal_k[8 + i] = c.zn * pm_pal0_k[12 + i]; b->d.pal_k = (const float(*)[16])b->pal_k; b->d.nrm_k = (const float(*)[4])pm_nrm5_k; } else { b->d.pal_k = NULL; b->d.nrm_k = NULL; }
            b->s = ss; b->s.k = kb; b->sd = rng[r].sd; b->nidx = rng[r].nidx; b->zp = 1; b->zn = c.zn; b->tk = kb;
            if (b->d.use5) b->d.p5 = &b->s.p5; /* PERF2: the pm5 block of this copy */
        }
    }
    if (emit) {
        pm_gpu_flush(); /* the walker batch open before this record goes out first */
        extern unsigned mfr_idx; /* TIK19 debug: the indices of the native model draws */
        for (int j = 0; j < nat_n; j++) { pm_gpu_native_submit_draw(&nat[j].d, nat[j].sd, nat[j].nidx, nat[j].d.u[0].dim != 0); mfr_idx += nat[j].nidx; }
        if (PMDL("culrep")) nd_culrep_draw(rec, c0, list, nr, rng, cr_sf0, cr_rf0, cr_rg0, cr_t0, cr_t1, cr_td0, cr_ip); /* CULL9 task 1 */
    }
    return nat_n;
}
