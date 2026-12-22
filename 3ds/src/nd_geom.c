/* nd_geom.c: the geometry group (plan_s10_path group G, GM-2). G_VTX (vertex load to the ring) and G_TRI1/G_TRI2 (draw_tri):
 * the triangle path, its clip and cull helpers, the epoch and state checks. Cut from the former pm_gbi.c and nd_walk.c without logic change (D12).
 * fold_axis stays in the former pm_gbi.c (the window fold of the rectangle path, used by nd_rect.c). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "ultra64.h"
#include "gbi_custom.h"
#include "nd_int.h"
#include "nd_cullbox.h"
#include "pm_gpu.h"
#include "nd.h"
#include "nd_snap.h"
__attribute__((weak)) void nd_snapchk_tri(void) {} /* NDR0A: strong in nd_snap.c; weak for the host units that link nd_geom.c */
__attribute__((weak)) unsigned char nd_snap_rpend; /* NDR0F1: strong in nd_snap.c */
const NdSnapBind* nd_ep_bs; /* NDR0G2: the blocks of the open epoch (nd_snap_eb), NULL = walker */
#include "pm_tex.h"
#include "pm_port.h"
#include "variables.h"
#include "nd_op.h"
#include "nd_api.h"
#include "nd_gtab.h"

/* GLOB: definitions moved here from the former pm_gbi.c (layout only). */
u8 vert_live[64];
int tri_since_vtx;
u8 vert_scr[64];
unsigned char vert_cb[64]; /* DIP1: clip bits of vert_p, made once at G_VTX */
extern float combined_k[4][4]; extern int pm_tw_on; /* nd_mtx_set.c, pm_nusys.c (INTERPB1) */
unsigned char vert_cbk[64]; /* INTERPB1: clip bits of the K view, made at G_VTX (gv loads); 0 without a K copy */
float vert_p[64][4]; /* PO2: clip space x y z w of a vertex, transformed once when it is loaded (G_VTX) */
u8 vert_litf[64]; /* GV5: bit 0 = loaded lit, bit 1 = loaded lit with texgen, bit 2 = the lights changed since (the colour was made then): the CPU path only */
u8 vert_gvf[64]; /* GV1: bit 0 = vert_p valid, bit 1 = the ring copy's S, T and colour read (gv_xf, GM-3). 3 for every vertex made. */
unsigned gv_fb[GVR_N], gv_load_n, gv_tri_n;
unsigned gp1_ld_in, gp1_ld_out, gp1_ld_cross, gp1_vx_in, gp1_vx_out, gp1_vx_cross;
unsigned short vert_ring[64], vert_gmi[64];
int gv_vc_vtx; /* PBATCH2: the open ring batch takes the plan's routed colour from its vertices (cm 1, ca 0) */
static unsigned gv_vc_block = ~0u; /* PBATCH2: the epoch in which a triangle met an older vertex after a colour change (the uniform path for it) */
unsigned vert_tss[64];
unsigned st_gpu_tri; /* triangles drawn by the raw path */
unsigned st_vx; /* PO2: vertices transformed at G_VTX, triangle corners read (the old code transformed one matrix product per corner) */
int pm_nolight = -1; /* F11-10: -1 = read the switch at first use, the Options row sets 0 or 1 */
unsigned st_lit, st_fogg, st_fogb, st_blc, st_tgen, st_tri; /* S25: draws that use lights, fog, blend colour, texgen */
int n_cmd, n_in, n_drop, n_out;

/* BTLUI3 (debug switch cplxtrace, cold): the fate of the complex HUD quads. hud_element.c stores each quad's vertex block (ctr_store); a
 * vertex load of one sets ctr_live and logs it (ctrv); nd_gv_tri logs each triangle while ctr_live (ctrt) and sets ctr_pend; the next raw
 * batch close logs it (ctrb, pm_gpu.c). */
const void* ctr_vtx[8];
unsigned ctr_n;
unsigned char ctr_live, ctr_pend;
static int ctr_sw = -1;
static int ctr_out, ctr_why, ctr_app, ctr_trip;
void ctr_store(const void* q) { ctr_vtx[ctr_n++ & 7u] = q; }
static int ctr_on(void) { if (ctr_sw < 0) ctr_sw = pm_debug_has("cplxtrace") ? 1 : 0; return ctr_sw; }
static int ctr_sc(const float* p, int k) { return p[3] != 0.f ? (int)(p[k] * 100.f / p[3]) : 0; }
static __attribute__((cold, noinline)) void ctr_vtx_log(const Vtx* src, unsigned n, unsigned v0, unsigned gmi, int cls) {
    int m = 0;
    for (int i = 0; i < 8; i++) if (ctr_vtx[i] == (const void*)src) m = 1;
    if (!m) return;
    ctr_live = 1;
    pm_log_d("ctrv f%u src %p n %u gmi %u cls %d cb %02x %02x %02x %02x p %d,%d,%d,%d", pm_frame_count(), (const void*)src, n, gmi, cls,
             vert_cb[v0 & 63u], vert_cb[(v0 + 1) & 63u], vert_cb[(v0 + 2) & 63u], vert_cb[(v0 + 3) & 63u],
             ctr_sc(vert_p[v0 & 63u], 0), ctr_sc(vert_p[v0 & 63u], 1), ctr_sc(vert_p[(v0 + 2) & 63u], 0), ctr_sc(vert_p[(v0 + 2) & 63u], 1));
}
static __attribute__((cold, noinline)) void ctr_tri_log(int r) {
    (void)r;
    pm_log_d("ctrt f%u out %d why %d app %d trip %d", pm_frame_count(), ctr_out, ctr_why, ctr_app, ctr_trip);
    ctr_pend = 1;
}

typedef NdGvP GvP;


float nd_eye_cull_e, nd_eye_cull_k; /* STEREO: the eye shift of the frame (pm_gpu.c begin): e and e * conv (cw = conv * nd_proj_wn); 0 in a mono frame */
int clip_bits4(const float* p) { /* the same bits as clip_bits, from a clip position x y z w */
    int b = 0;
    float w = p[3];
    float wx = w + (w < 0.f ? -w : w) * nd_eye_cull_e + nd_eye_cull_k * nd_proj_wn; /* STEREO: out of an x plane for both eyes (x moves by at most e (|w| + cw)); w in a mono frame */
    if (p[0] < -wx) b |= 1;
    if (p[0] > wx) b |= 2;
    if (p[1] < -w) b |= 4;
    if (p[1] > w) b |= 8;
    if (p[2] > w) b |= 32;
    return b;
}


/* FLK1: screen area sign of a triangle from clip positions (x y z w, the vert_p layout). Both copies of the cull test use it. */
float cull_cross(const float* p1, const float* p2, const float* p3) {
    float ex1 = p1[0] * p2[3] - p2[0] * p1[3], ey1 = p1[1] * p2[3] - p2[1] * p1[3];
    float ex2 = p3[0] * p2[3] - p2[0] * p3[3], ey2 = p3[1] * p2[3] - p2[1] * p3[3];
    float cross = (ex1 * ey2 - ey1 * ex2) * (p1[3] * p3[3]);
    if ((p1[3] < 0) ^ (p2[3] < 0) ^ (p3[3] < 0)) cross = -cross;
    return cross;
}

static unsigned char gv_clip_k(const Vtx* v) { /* INTERPB1: clip bits of an object vertex under the K view (combined_k) */
    const float(*m)[4] = combined_k;
    float x = (float)v->v.ob[0], y = (float)v->v.ob[1], z = (float)v->v.ob[2];
    float p[4] = { m[0][0] * x + m[1][0] * y + m[2][0] * z + m[3][0], m[0][1] * x + m[1][1] * y + m[2][1] * z + m[3][1],
                   m[0][2] * x + m[1][2] * y + m[2][2] * z + m[3][2], m[0][3] * x + m[1][3] * y + m[2][3] * z + m[3][3] };
    return (unsigned char)clip_bits4(p);
}
int nd_spr_walk; /* WALLSHADE: 1 while nd_walk_spr runs the walker words of a sprite (the shaded sprite fallback) */
void gv_params_calc(unsigned tss, GvP* o) { int tw = 1, th = 1; pm_tex_size(&tw, &th); nd_bsrc = nd_ep_bs; NdGvC gc; nd_apw_gvc(&gc); pm_gbi_gv_at(tss, ND_GEOM(), tw, th, o, &gc); /* NWS4C */ nd_bsrc = NULL; if (nd_ap->in.dual_on && nd_spr_walk) for (int q = 0; q < 4; q++) { o->cm[q] *= dual_f[q]; o->ca[q] *= dual_f[q]; } } /* S3N-3b: not static, the ndmcheck compare calls it. KZN04: the shade colour of a shaded sprite, only for the sprite (WALLSHADE) */ /* NWS4B */

/* GVIN1: debug dump of the NdGvIn of each pm_gbi_gv_at call (switch gvin). This is the one place that builds NdGvIn for all three callers
 * (walker gv_params_calc, model nd_model_set, sprite pm_gpu). Lines: `gvin hdr sizeof S lt 6 lk 6` once per run, then per call the chunks
 * `gvin f<frame> c<call> <k>/<n> <hex>` (up to 120 hex digits each): the NdGvIn bytes, then the lt entries (lt_n * 6 bytes), then lk (6 bytes).
 * The pointer words of NdGvIn (lt, lk) are written too; the loader (tools/nd_order_test.c --corpus) replaces them. Caps: 64 lines per frame, 4000 per run. */
#define GVIN_CHUNK 120
#define GVIN_FRAME_MAX 64
#define GVIN_RUN_MAX 4000
static unsigned gvin_f = 0xffffffffu, gvin_c, gvin_fl, gvin_tot;
static int gvin_hdr;
static void gvin_dump(const NdGvIn* in) {
    static char hx[2 * (sizeof(NdGvIn) + 8 * 6 + 6) + 1];
    static char ch[GVIN_CHUNK + 1];
    unsigned f = pm_frame_count(), nb, nl, k, b, p = 0;
    const uint8_t* src;
    if (f != gvin_f) { gvin_f = f; gvin_c = 0; gvin_fl = 0; }
    gvin_c++;
    if (in->lt_n > 8) return;
    nb = (unsigned)sizeof(NdGvIn) + in->lt_n * 6u + 6u;
    nl = (2u * nb + GVIN_CHUNK - 1u) / GVIN_CHUNK;
    if (gvin_fl + nl > GVIN_FRAME_MAX || gvin_tot + nl + 1u > GVIN_RUN_MAX) return;
    if (!gvin_hdr) { gvin_hdr = 1; gvin_tot++; pm_log("gvin hdr sizeof %u lt 6 lk 6", (unsigned)sizeof(NdGvIn)); }
    /* the bytes: struct, lt, lk (the bytes go through a byte buffer, so the hex is in address order) */
    {
        uint8_t bytes[2 * (sizeof(NdGvIn) + 8 * 6 + 6)];
        src = (const uint8_t*)in; for (b = 0; b < sizeof(NdGvIn); b++) bytes[p++] = src[b];
        for (b = 0; b < in->lt_n; b++) { const uint8_t* q = (const uint8_t*)&in->lt[b]; bytes[p++] = q[0]; bytes[p++] = q[1]; bytes[p++] = q[2]; bytes[p++] = q[3]; bytes[p++] = q[4]; bytes[p++] = q[5]; }
        for (b = 0; b < 6; b++) bytes[p++] = in->lk ? (uint8_t)((const int8_t*)in->lk)[b] : 0u;
        for (b = 0; b < nb; b++) { static const char dg[] = "0123456789abcdef"; hx[2u * b] = dg[bytes[b] >> 4]; hx[2u * b + 1u] = dg[bytes[b] & 15u]; }
        hx[2u * nb] = 0;
    }
    for (k = 0; k < nl; k++) {
        unsigned len = 2u * nb - k * GVIN_CHUNK; if (len > GVIN_CHUNK) len = GVIN_CHUNK;
        memcpy(ch, hx + k * GVIN_CHUNK, len); ch[len] = 0;
        pm_log("gvin f%u c%u %u/%u %s", f, gvin_c, k + 1u, nl, ch);
    }
    gvin_fl += nl; gvin_tot += nl;
}

/* S3N-3c: the draw parameters at geometry geo (the lighting, texgen and fog bits of the batch), the rest as the walker state */
void pm_gbi_gv_at(unsigned tss, uint32_t geo, int tw, int th, GvP* o, const NdGvC* gc) { /* NWS4C */
    NdGvIn in;
    unpack8(gc->env, in.en);
    unpack8(gc->plan_vtx, in.vc);
    in.tss = tss;
    in.lighting = (geo & G_LIGHTING) != 0; in.texgen = (geo & G_TEXTURE_GEN) != 0; in.fog = (geo & G_FOG) != 0;
    in.comb5 = gc->comb5; in.plan_active = gc->plan_active; /* ORDER2: from the record, not the walker */
    in.plan_vtx_ok = gc->plan_vtxname != PM_NM_SHADE && gc->plan_vtxname != PM_NM_NONE;
    in.alpha_shade = nd_cw_ashade(gc->w0, gc->w1); /* NWS2 */ /* NWS4C */
    in.boost = gc->dual_on && ((gc->w0 >> 5) & 0xf) == G_CCMUX_SHADE && ((gc->w1 >> 24) & 0xf) == G_CCMUX_ENVIRONMENT && (gc->w0 & 0x1f) == G_CCMUX_COMBINED && ((gc->w1 >> 6) & 7) == G_CCMUX_COMBINED; /* NWS4C */
    in.primz = (gc->oml & (1u << G_MDSFT_ZSRCSEL)) != 0; in.prim_z = gc->primz; /* NWS4C */
    in.envc = gc->env; in.plan_vtx = gc->plan_vtx; /* NWS4C */
    in.tw = tw; in.th = th;
    in.shs = gc->shs; in.sht = gc->sht;
    in.tex_on = gc->tex_on; /* NC0V */
    in.vp[0] = gc->vp[0]; in.vp[1] = gc->vp[1]; in.vp[2] = gc->vp[2]; in.vp[3] = gc->vp[3];
    in.tile_x0 = gc->tile_x0; in.tile_y0 = gc->tile_y0; in.tile_fx = gc->tile_fx; in.tile_fy = gc->tile_fy;
    in.fogmix = gc->fogmix && (geo & G_FOG); /* FOGMIX1: the caller says the fog switch (walker: fogmix_on; model and sprite: their own mix kind 2), not a global here */
    in.zc_ok = 0; in.za = 1.f; in.zb = 0.f;
    if (in.fogmix) in.zc_ok = pm_gpu_gv_zcoef(&in.za, &in.zb);
    in.fog_fm = (int16_t)(gc->fogf >> 16); in.fog_fo = (int16_t)gc->fogf; /* NC0V */
    in.lt = gc->lt; in.lt_n = gc->lt_n; in.lk = gc->lk; /* ORDER2 */
    if (PMDL("gvin")) gvin_dump(&in); /* GVIN1: debug dump, reads only; sees the NdGvIn that nd_gv_params gets */
    nd_gv_params(&in, o);
}

unsigned tri_flags(void) { /* NWS4B */
    unsigned f = 0, bl = nd_ap->oml; /* NWS4B */
    int two = ((nd_ap->in.omode_h >> G_MDSFT_CYCLETYPE) & 3) == 1; /* NWS4B */
    unsigned a1 = (bl >> 30) & 3, a2 = (bl >> 22) & 3, b1 = (bl >> 28) & 3, b2 = (bl >> 20) & 3;
    if (ND_GEOM() & G_LIGHTING) f |= 1;
    if (ND_GEOM() & G_FOG) f |= 2;
    if (ND_GEOM() & G_TEXTURE_GEN) f |= 4;
    if (two ? (b1 == 3 || b2 == 3 || a1 == 3 || a2 == 3) : (a1 == 3 || a2 == 3)) f |= 8;
    if (two ? (b1 == 2 || b2 == 2 || a1 == 2 || a2 == 2) : (a1 == 2 || a2 == 2)) f |= 16;
    return f;
}

void tri_stats_add(unsigned f, unsigned n) {
    st_tri += n;
    if (f & 1) st_lit += n;
    if (f & 2) st_fogg += n;
    if (f & 4) st_tgen += n;
    if (f & 8) st_fogb += n;
    if (f & 16) st_blc += n;
}


/* GV1: make what the CPU path reads from the ring copy of a vertex: the clip position with its exact reject bits, S and T, the colour. */
void gv_xf(int sl) {
    if (vert_gvf[sl] == 3) return;
    const Vtx* r = (const Vtx*)(pm_gpu_gring() + 16u * vert_ring[sl]);
    if (!(vert_gvf[sl] & 1)) {
        const float(*m)[4] = gm_tab[vert_gmi[sl]];
        float x = (float)r->v.ob[0], y = (float)r->v.ob[1], z = (float)r->v.ob[2];
        float* p = vert_p[sl];
        p[0] = m[0][0] * x + m[1][0] * y + m[2][0] * z + m[3][0];
        p[1] = m[0][1] * x + m[1][1] * y + m[2][1] * z + m[3][1];
        p[2] = m[0][2] * x + m[1][2] * y + m[2][2] * z + m[3][2];
        p[3] = m[0][3] * x + m[1][3] * y + m[2][3] * z + m[3][3];
        vert_cb[sl] = (unsigned char)clip_bits4(p);
    }
    vert_gvf[sl] = 3;
}

/* GV5: the lights are about to change (G_MOVEMEM light, G_MW_NUMLIGHT). A lit vertex that is still in the ring has not seen its colour yet: make it now with the old lights and keep it on the CPU path. */
int lit_pending; /* a lit vertex was loaded to the ring since the last lit_freeze */
void lit_freeze(void) {
    if (!lit_pending) return; /* no vertex was loaded lit since the last freeze */
    lit_pending = 0;
    for (int s = 0; s < 64; s++) {
        if (!vert_live[s] || !(vert_litf[s] & 3) || (vert_litf[s] & 4) || vert_ring[s] == GV_NONE) continue;
        if (vert_gvf[s] != 3) gv_xf(s);
        vert_litf[s] |= 4;
    }
}


int gv_lit_ok(void) { if (pm_nolight < 0) pm_nolight = pm_debug_has("nolight"); return pm_gpu_gv5_ok() && !pm_nolight; }
int gv_fog_gpu_ok(void) { return pm_gpu_gv5_ok() && pm_gpu_gv_zcoef(NULL, NULL); }


/* GV1b: state epoch. gv_epoch goes up at every display list op that is not a vertex load, a triangle, a matrix op or a list jump. The decision that depends on state
 * only (fallback reason, cull mode, the combiner, texture and render sync, the draw parameters) is made once per epoch and per texture scale, not per triangle. */
unsigned gv_epoch = 1, ep_epoch; unsigned ep_osc, ep_fl, ep_n, ep_pepoch, ep_ptss, ep_open_gen, ep_open_epoch, ep_open_tss, ep_open_gmi;

int ep_why, ep_ct, ep_cullboth, ep_open, ep_t1f; /* ep_t1f: TEXEL1 reads an off-screen window: nd_gv_tri folds the window per triangle (t1_fold_tri) */

GvP ep_p;


void ep_flush_stats(void) { if (ep_n) { tri_stats_add(ep_fl, ep_n); ep_n = 0; } }

/* what the state alone says: a reason to leave the GPU path (or -1), the cull type, CULL_BOTH */
int gv_state_why(int* ct, int* both) { /* NWS4B */
    unsigned cg = ND_GEOM() & G_CULL_BOTH;
    *ct = cg == G_CULL_FRONT ? 1 : cg == G_CULL_BACK ? 2 : 0;
    *both = cg == G_CULL_BOTH;
    if ((ND_GEOM() & G_LIGHTING) && !gv_lit_ok()) return GVR_LIT;
    if (fogmix_on && (ND_GEOM() & G_FOG) && !gv_fog_gpu_ok()) return GVR_FOG;
    if (ND_ROLE(0) == ROLE_DEPTH && (nd_ap->oml & (1u << G_MDSFT_ZSRCSEL))) return GVR_ZMARK; /* MERLON: a depth-image draw with the primitive depth source stays refused; the pixel depth source is the zmark draw of gv_epoch_enter */ /* NWS4B */
    return -1;
}

/* the first triangle (or DLC2 range) after a state change */
extern int nd_dq_on; /* nd_direct.c */
int nd_zmark_own(uint32_t ol, uint32_t oh, uint32_t prim, float* zn) { const int on = nd_img_role_m(0, ol, oh) == ROLE_DEPTH; *zn = on ? 2.f * depth_of_word(word_5551(prim)) - 1.f : 0.f; return on; } /* STATELEAK: the rule of gv_epoch_enter's zmark on the record's own words (pm_gpu model zmark) */
void gv_epoch_enter(void) { /* NWS4B */
    ep_flush_stats();
    ep_why = gv_state_why(&ep_ct, &ep_cullboth);
    ep_t1f = 0;
    nd_ep_bs = nd_snap_rpend ? nd_snap_eb() : nd_snap_eb_of(nd_gs ? nd_gs->b : nd_ap->b); /* NC0C */
    nd_bsrc_chk(nd_ep_bs, nd_snap_rpend ? 1u : 2u);
    if (ep_why < 0 && !ep_cullboth) {
        ep_fl = tri_flags();
        nd_bsrc = nd_ep_bs; /* NDR0G2 */
        if (!nd_dq_on) { /* S5CHUDA: a direct quad has bound tile 0 itself (nd_direct_quad) */
            nd_tile_bind(nd_ap->in.use_t1 ? 1 : 0); /* NWS4B */
            dual_bind();
        }
        if (nd_snap_rpend) nd_snap_render(); /* NDR0F2: the snap of this triangle; NAT3D: no snap, the render state of the last snap stays */
        /* MERLON (B3b case 6 on the ring path): a model drawn into the z-buffer image (crystal ball depth mask, mac_01) tests its own depth against the world
         * and writes the constant depth of the PRIM word where it is nearer (pm_gpu zmark, two native passes). nd_rnd_sync turned it off.
         * The mask is the model's silhouette, drawn with no face culling: the ball disc (tama list word D9FFFFFF 00200400, G_CULL_BACK) runs in the
         * custom pre list under the model matrix without the billboard turn (nd_recs.c rec_apply order) and reaches the GPU back-facing (cull 2), so
         * all 10 triangles were culled and no pixel was marked. */
        if (ND_ROLE(0) == ROLE_DEPTH) { ep_ct = 0; pm_gpu_set_zmark(1, 2.f * depth_of_word(word_5551(nd_ap->in.prim)) - 1.f); } /* NWS4B */
        /* TEXEL1: the GPU reads tile 1 through the second texture unit and the uv map of dual_bind (uvx). An off-screen TEXEL1 needs the window fold of t1_fold per draw: nd_gv_tri does it per triangle (t1_fold_tri, ep_t1f). */
        if (plan_active && cur_plan.uses_tex1) {
            if (!ND_BTD(0)->valid || !ND_BTD(1)->valid) ep_why = GVR_TEX1;
            else if (pm_tex_aux_off_idx() >= 0) ep_t1f = 1;
        }
        nd_bsrc = NULL; /* NDR0G2 */
    }
    ep_epoch = gv_epoch;
    ep_pepoch = 0;
}

/* GV1: one triangle of ring vertices. Returns 1 when it is done (rejected or sent to the GPU). Returns 0 when the CPU path must take it (reason in gv_fb). */
extern unsigned char pm_gv_rejm; /* pm_gpu.c */
extern int pm_cpu_cull; /* FLK9: pm_options.c, the CPU cull switch: 0 (boot) rejects no triangle here */
static int gv_tri_core(const int* idx) {
    int a = idx[0], b = idx[1], c = idx[2];
    int why = -1;
    const unsigned rm = nd_rej_rm(pm_gv_rejm, !pm_cpu_cull); /* CULL4 (0 when the switch is on). WIDE4: 0x2c with wide and an orthographic matrix (pm_gpu_set_mvp): the UI spans clip x -1.25..1.25, so the x planes reject nothing (the GPU clips at the screen edge) */
    if (nd_tri_out_view(vert_cb[a], vert_cb[b], vert_cb[c], vert_cbk[a], vert_cbk[b], vert_cbk[c], rm, pm_tw_on)) { n_out++; ctr_out = 1; PH_ADD(C_GVREJ, 1); GP_LAP(GPL_EARLY); return 1; }
    if ((vert_cb[a] | vert_cb[b] | vert_cb[c]) & 0x2f) {
        if (!(vert_gvf[a] & 1) && vert_cb[a]) gv_xf(a);
        if (!(vert_gvf[b] & 1) && vert_cb[b]) gv_xf(b);
        if (!(vert_gvf[c] & 1) && vert_cb[c]) gv_xf(c);
        if (nd_tri_out_view(vert_cb[a], vert_cb[b], vert_cb[c], vert_cbk[a], vert_cbk[b], vert_cbk[c], rm, pm_tw_on)) { n_out++; ctr_out = 1; PH_ADD(C_GVREJ, 1); GP_LAP(GPL_EARLY); return 1; }
    }
    if (vert_scr[a] | vert_scr[b] | vert_scr[c]) why = GVR_SCR;
    else if (vert_tss[a] != vert_tss[b] || vert_tss[a] != vert_tss[c]) why = GVR_TSS;
    else if ((vert_litf[a] | vert_litf[b] | vert_litf[c]) || (ND_GEOM() & G_LIGHTING)) { /* GV5: the vertices were loaded with the lighting state of now, and the lights did not change since (the RSP lights at the load) */
        unsigned want = (ND_GEOM() & G_LIGHTING) ? 1u | ((ND_GEOM() & G_TEXTURE_GEN) ? 2u : 0u) : 0u;
        if (((vert_litf[a] | vert_litf[b] | vert_litf[c]) & 4) || vert_litf[a] != want || vert_litf[b] != want || vert_litf[c] != want) why = GVR_LIT;
    }
    if (why < 0) {
        if (ep_epoch != gv_epoch) gv_epoch_enter(); /* the first triangle after a state change */
        why = ep_why;
    }
    if (why < 0) {
        unsigned tss = vert_tss[a];
        if (ep_cullboth) { n_out++; ctr_out = 2; GP_LAP(GPL_EARLY); return 1; }
        if (ep_pepoch != gv_epoch || ep_ptss != tss) {
            gv_params_calc(tss, &ep_p);
            gv_vc_vtx = gv_vc_block != gv_epoch && plan_active && cur_plan.vtxname != PM_NM_SHADE && cur_plan.vtxname != PM_NM_NONE && !ep_p.boost && !ep_p.fxon; /* PBATCH2 */
            if (gv_vc_vtx) for (int q = 0; q < 4; q++) { ep_p.cm[q] = 1.f; ep_p.ca[q] = 0.f; }
            pm_gpu_set_rgb_scale(ep_p.boost ? 2 : 1);
            ep_pepoch = gv_epoch; ep_ptss = tss;
        }
        extern unsigned gv_vc_vbase; /* PBATCH2: an older vertex after a colour change: the uniform path */
        if (gv_vc_vtx && (vert_ring[a] < gv_vc_vbase || vert_ring[b] < gv_vc_vbase || vert_ring[c] < gv_vc_vbase)) {
            gv_vc_block = gv_epoch; pm_gpu_flush(); gv_params_calc(tss, &ep_p); pm_gpu_set_rgb_scale(ep_p.boost ? 2 : 1);
            ep_pepoch = gv_epoch; ep_ptss = tss; gv_vc_vtx = 0;
        }
        if (gv_vc_vtx) { extern void pm_gpu_gvtx_colour(unsigned v, uint32_t rgba); pm_gpu_gvtx_colour(vert_ring[a], cur_plan.vtx); pm_gpu_gvtx_colour(vert_ring[b], cur_plan.vtx); pm_gpu_gvtx_colour(vert_ring[c], cur_plan.vtx); }
        if (ep_t1f) {
            if ((vert_litf[a] | vert_litf[b] | vert_litf[c]) & 2) { ctr_why = GVR_TEX1; gv_fb[GVR_TEX1]++; PH_ADD(C_GVFB, 1); return 0; } /* a texgen vertex keeps the refusal */
            unsigned rt[3] = { vert_ring[a], vert_ring[b], vert_ring[c] };
            t1_fold_tri(rt, tss); /* a changed window map flushes the open batch (flush_gen), a new batch opens below */
        }
        ep_n++;
        if (ep_open && ep_open_gen == pm_gpu_flush_gen() && ep_open_epoch == gv_epoch && ep_open_tss == tss && pm_gpu_gappend((unsigned)vert_ring[a], (unsigned)vert_ring[b], (unsigned)vert_ring[c], vert_gmi[a], vert_gmi[b], vert_gmi[c])) {
            ctr_app = 1; gp3_t0_surv(); n_in++; st_gpu_tri++; gv_tri_n++; PH_ADD(C_GVTRI, 1); GP_LAP(GPL_EMIT); return 1;
        }
        unsigned gg[3] = { vert_gmi[a], vert_gmi[b], vert_gmi[c] }, ri[3] = { vert_ring[a], vert_ring[b], vert_ring[c] }, ro[3];
        unsigned mvm = 0; /* TRI-2: a moved copy (edge vertex) is not the ring slot of the CPU path */
        if (pm_gpu_gtrip((const float(*)[4][4])gm_tab, gg, ep_p.vp, ep_p.uvso, ep_p.cm, ep_p.ca, ep_p.zm, ep_ct, ep_p.fxon ? &ep_p.fx : NULL, ri, ro, &mvm)) {
            if (!(mvm & 1u)) vert_ring[a] = (unsigned short)ro[0];
            if (!(mvm & 2u)) vert_ring[b] = (unsigned short)ro[1];
            if (!(mvm & 4u)) vert_ring[c] = (unsigned short)ro[2];
            ep_open = 1; ep_open_gen = pm_gpu_flush_gen(); ep_open_epoch = gv_epoch; ep_open_tss = tss;
            ctr_trip = 1; gp3_t0_surv(); n_in++; st_gpu_tri++; gv_tri_n++; PH_ADD(C_GVTRI, 1); GP_LAP(GPL_EMIT); return 1;
        }
        ep_n--; ep_open = 0;
        why = GVR_REFUSE;
    }
    ctr_why = why;
    gv_fb[why]++;
    PH_ADD(C_GVFB, 1);
    return 0;
}

/* BTLUI3: a triangle of a traced quad (ctr_live, set by the vertex load of the quad) gets one ctrt line */
int nd_gv_tri(const int* idx) {
    if (!ctr_live) return gv_tri_core(idx);
    ctr_out = 0; ctr_why = -1; ctr_app = 0; ctr_trip = 0;
    int r = gv_tri_core(idx);
    ctr_tri_log(r);
    return r;
}

/* PF1: software prefetch (PLD) of the display list, list targets and vertex data. The ARM11 of the O3DS has no hardware prefetcher and a small L1. Azahar has no cache model: no change there. */
unsigned tri_drop[2], tri_deadslot; /* DEL: triangles dropped at the draw_tri drop site, printed as tridrop in rect_log */
/* DEL: one tridrop line per rect_log: triangles dropped since the last line (tri_drop, reset here) and the gv_fb reasons as deltas (gv_fb is not reset: other readers). */
void nd_tridrop_log(unsigned f) {
    static unsigned gvfb_snap[GVR_N];
    pm_log_d("tridrop f%u none %u scr %u tss %u lit %u fog %u zmark %u tex1 %u refuse %u t1fold %u", f, tri_drop[0], gv_fb[GVR_SCR] - gvfb_snap[GVR_SCR], gv_fb[GVR_TSS] - gvfb_snap[GVR_TSS], gv_fb[GVR_LIT] - gvfb_snap[GVR_LIT], gv_fb[GVR_FOG] - gvfb_snap[GVR_FOG], gv_fb[GVR_ZMARK] - gvfb_snap[GVR_ZMARK], gv_fb[GVR_TEX1] - gvfb_snap[GVR_TEX1], gv_fb[GVR_REFUSE] - gvfb_snap[GVR_REFUSE], t1fold_n);
    t1fold_n = 0;
    memcpy(gvfb_snap, gv_fb, sizeof gvfb_snap);
    tri_drop[0] = tri_drop[1] = 0;
}
int tri_prep_ok; /* PG4: nd_img_check and box_fold_sync ran for this op */
void draw_tri(unsigned w);

/* ITEMFX1: a native entity draw (nd_eg_run) leaves no vertex slot live, but the interpreter would leave the slots of its last loads live
 * for a later list that has triangles and no vertex load (got_item_outline: part 0 loads 16 vertices, parts 1-3 are triangle lists). The
 * native end records the vertex loads of its list; the first triangle that reads a dead slot replays those loads (nd_vtx_restore). Any
 * other vertex load, a new frame and a freed list drop the record (nd_vtx_pend_drop). */
const NdW2* nd_vtx_pend; unsigned nd_vtx_pend_n, nd_vtx_restored;
void nd_vtx_native_end(const NdW2* fw, unsigned nops) {
    tri_since_vtx = 1; memset(vert_live, 0, sizeof vert_live); dlc_dirty = 1;
    nd_vtx_pend = fw; nd_vtx_pend_n = nops;
}
__attribute__((noinline, cold)) void nd_vtx_restore(void) {
    const NdW2* fw = nd_vtx_pend; const unsigned n = nd_vtx_pend_n;
    nd_vtx_pend_n = 0u; nd_vtx_pend = NULL;
    for (unsigned i = 0; i < n; i++) {
        if ((fw[i].words.w0 >> 24) != ND_FS_VTX) continue;
        tri_since_vtx = 1; /* a load at slot 0 starts a new mesh, as after the triangles of the list */
        nd_geom_vtx(fw[i].words.w0, fw[i].words.w1, fw, ND_GEOM(), ND_TSS());
    }
    nd_vtx_restored++;
}

void draw_tri(unsigned w) {
    int i0 = (int)((w >> 16) & 0xff) / 2;
    int i1 = (int)((w >> 8) & 0xff) / 2;
    int i2 = (int)(w & 0xff) / 2;
    int idx[3];
    if (nd_ls_on) nd_ls_ord++;
    GP_START();
    gp_ntri++;
    n_cmd++;
    tri_since_vtx = 1;
    if (i0 < 0 || i1 < 0 || i2 < 0 || i0 > 63 || i1 > 63 || i2 > 63) {
        n_drop++;
        return;
    }
    if (__builtin_expect(nd_vtx_pend_n != 0u, 0) && (!vert_live[i0] || !vert_live[i1] || !vert_live[i2])) nd_vtx_restore(); /* ITEMFX1 */
    if (!vert_live[i0] || !vert_live[i1] || !vert_live[i2]) {
        n_drop++;
        if (dlc_dirty) dlc_c.slotfix++; /* DLC1: a vertex that the interpreter would have kept live after a replayed list */
        return;
    }
    idx[0] = i0;
    idx[1] = i1;
    idx[2] = i2;
    if (!tri_prep_ok) { if (ep_osc != gv_epoch) { nd_img_check(); ep_osc = gv_epoch; } tri_prep_ok = 1; } /* NCS2 */ /* PG4: the second triangle of a G_TRI2 sees the same state */
    if (nd_ls_on) nd_lsr_tri(nd_ls_ord - 1u);
    if (nd_snap_arm && ep_epoch == gv_epoch && nd_snap_bnew(nd_ep_bs)) gv_epoch++; /* NDR0G2: other tile words than the open epoch: a new epoch */
    nd_snap_rpend = nd_snap_arm | nd_ls_on; /* NCONV1D2: a list triangle binds from its range snap. NDR0F1B: only the epoch of this triangle compares its snap; a rectangle never sets it */
    if (nd_snap_arm) { nd_snapchk_tri(); if (ep_epoch == gv_epoch) nd_snap_rpend = 0; } /* DEL3A: the bind and rnd compares are deleted */ /* NDR0A: the armed snapchk compare (nd_snap.c). NDR0F1: no new epoch at this triangle: compare the render block of the open epoch now */
    { /* GV1: ring vertices go to the GPU with no CPU transform. The rest reads the ring copy. */
        const int done = vert_ring[i0] != GV_NONE && vert_ring[i1] != GV_NONE && vert_ring[i2] != GV_NONE && nd_gv_tri(idx);
        nd_snap_rpend = 0; /* NDR0F1B */ /* NCONV1D2 */
        if (done) return;
    }
    /* TRI-4: no CPU triangle path. A triangle the ring did not take is dropped and counted (DEL): tri_drop[0] a vertex not on the ring, tri_drop[1] all on the ring and nd_gv_tri refused (gv_fb names why) */
    tri_drop[(vert_ring[i0] == GV_NONE || vert_ring[i1] == GV_NONE || vert_ring[i2] == GV_NONE) ? 0 : 1]++;
    if (vert_ring[i0] == GV_NONE || vert_ring[i1] == GV_NONE || vert_ring[i2] == GV_NONE) tri_deadslot++; /* CULL9: the dead-slot drop (a vertex index with no ring copy), = tri_drop[0] */
    n_drop++;
}

/* NATIVEAPI S4 (nd_parts_run): one flat particle list drawn from the ring with the state of now. The triangle path of draw_tri and nd_gv_tri
 * (the epoch and the state checks, the GPU append and the GPU triangle, the refusal count), with the vertex state of the ring copy in
 * rs[] (no CPU vertex state is kept). No CPU clip test: nd_gv_tri only skipped triangles wholly outside one view plane, which draw no pixel on
 * the GPU either. Lit and refused loads return 0 before any triangle: the caller runs the list. S7CONV: the list comes as its native table
 * (nd_gtab.h, NDG_F_PARTS: every load source mapped and inside 64 slots, every index inside the loads), read as sequential 8-byte ops; no
 * list word is read. */
__attribute__((weak)) void nd_snap_plog(void) {} /* NAT2E: strong in nd_snap.c; weak for the host units that link nd_geom.c */
int nd_part_draw(const NdNDev* t) {
    const unsigned tot = t->fl >> 16; /* S4MULTI: the room for every load of the list, checked before the first draw */
    nd_vtx_pend_n = 0u; memset(vert_live, 0, sizeof vert_live);
    if (!pm_gpu_gv_room(tot + 64u)) { extern int ring_need(unsigned nv, unsigned ni); if (ring_need(tot + 64u, 384u)) memset(vert_ring, 0xff, sizeof vert_ring); } /* HUDRING, as nd_geom_vtx */
    if (!pm_gpu_gv_room(tot)) return 0; /* S4MULTI: every load of the list fits, so no later load fails after a draw */
    if (ND_GEOM() & G_LIGHTING) return 0;
    const unsigned gmi = gv_matrix_id(0);
    if (gmi == GV_NONE) return 0;
    unsigned short rs[64];
    const unsigned tss = ND_TSS();
    for (unsigned q = 0; q < t->nu; q++) { /* DEL5B1: the entry units of the list */
        const uint32_t w0 = t->u[2u * q], w1 = t->u[2u * q + 1u];
        const unsigned id = w0 >> 24;
        if (w0 == ND_NOP_A) continue; /* a sync or a no-op: no op */
        if (id == ND_FS_VTX) { /* slots v0 .. v0 + n - 1 of the ring copy (the first load: slot 0) */
            const unsigned n2 = (w0 >> 12) & 0xffu, v0 = ((w0 >> 1) & 0x7fu) - n2;
            const int r2 = pm_gpu_gvtx_load((const Vtx*)(uintptr_t)w1, n2);
            if (r2 < 0) return 0;
            PH_ADD(C_VTXLOAD, n2); PH_ADD(C_GVLOAD, n2); gv_load_n += n2;
            for (unsigned i = 0; i < n2; i++) rs[v0 + i] = (unsigned short)(r2 + (int)i);
            continue;
        }
        if (id != ND_FS_TRI1 && id != ND_FS_TRI2) break; /* NDG_END */
        for (unsigned h = 0; h < (id == ND_FS_TRI2 ? 2u : 1u); h++) { /* DEL5B1: a TRI2 unit is 2 triangles; a continue below goes to the next triangle */
            const uint32_t w = h ? w1 : w0;
            const unsigned i0 = ((w >> 16) & 0xffu) / 2u, i1 = ((w >> 8) & 0xffu) / 2u, i2 = (w & 0xffu) / 2u;
            GP_START();
            gp_ntri++;
            n_cmd++;
            tri_since_vtx = 1;
            if (ep_osc != gv_epoch) { nd_img_check(); ep_osc = gv_epoch; } /* NCS2 */
            if (nd_ls_on) { nd_ls_ord++; nd_lsr_tri(nd_ls_ord - 1u); } /* NREC4: the instance snap */
            const unsigned char sn = nd_snap_arm; /* NAT5E: the stream instance snap */
            if (sn && ep_epoch == gv_epoch && nd_snap_bnew(nd_ep_bs)) gv_epoch++;
            nd_snap_rpend = 1; /* NAT5E: a particle triangle binds from the current snap, as the old table run (nd_ls_on 1) */ if (sn) { nd_snap_plog(); nd_snapchk_tri(); if (ep_epoch == gv_epoch) nd_snap_rpend = 0; } /* NAT2E: the instance snap combine, as draw_tri :353 */
            if (ep_epoch != gv_epoch) gv_epoch_enter(); /* the first triangle after a state change */
            nd_snap_rpend = 0; /* NREC4 */
            if (ep_why >= 0) { gv_fb[ep_why]++; tri_drop[1]++; n_drop++; continue; }
            if (ep_cullboth) { n_out++; GP_LAP(GPL_EARLY); continue; }
            if (ep_pepoch != gv_epoch || ep_ptss != tss) {
                gv_params_calc(tss, &ep_p);
                gv_vc_vtx = gv_vc_block != gv_epoch && plan_active && cur_plan.vtxname != PM_NM_SHADE && cur_plan.vtxname != PM_NM_NONE && !ep_p.boost && !ep_p.fxon; /* S4COL: as nd_gv_tri (PBATCH2) */
                if (gv_vc_vtx) for (int q = 0; q < 4; q++) { ep_p.cm[q] = 1.f; ep_p.ca[q] = 0.f; }
                pm_gpu_set_rgb_scale(ep_p.boost ? 2 : 1);
                ep_pepoch = gv_epoch; ep_ptss = tss;
            }
            if (gv_vc_vtx) { extern void pm_gpu_gvtx_colour(unsigned v, uint32_t rgba); pm_gpu_gvtx_colour(rs[i0], cur_plan.vtx); pm_gpu_gvtx_colour(rs[i1], cur_plan.vtx); pm_gpu_gvtx_colour(rs[i2], cur_plan.vtx); } /* S4COL: the instance's vertices are loaded after its prim op */
            if (ep_t1f) {
                unsigned rt[3] = { rs[i0], rs[i1], rs[i2] };
                t1_fold_tri(rt, tss); /* a changed window map flushes the open batch (flush_gen), a new batch opens below */
            }
            ep_n++;
            if (ep_open && ep_open_gen == pm_gpu_flush_gen() && ep_open_epoch == gv_epoch && ep_open_tss == tss && pm_gpu_gappend((unsigned)rs[i0], (unsigned)rs[i1], (unsigned)rs[i2], gmi, gmi, gmi)) {
                gp3_t0_surv(); n_in++; st_gpu_tri++; gv_tri_n++; PH_ADD(C_GVTRI, 1); GP_LAP(GPL_EMIT); continue;
            }
            const unsigned gg[3] = { gmi, gmi, gmi }, ri[3] = { rs[i0], rs[i1], rs[i2] };
            unsigned ro[3], mvm = 0; /* TRI-2: a moved copy (edge vertex) is not the ring slot of the CPU path */
            if (pm_gpu_gtrip((const float(*)[4][4])gm_tab, gg, ep_p.vp, ep_p.uvso, ep_p.cm, ep_p.ca, ep_p.zm, ep_ct, ep_p.fxon ? &ep_p.fx : NULL, ri, ro, &mvm)) {
                if (!(mvm & 1u)) rs[i0] = (unsigned short)ro[0];
                if (!(mvm & 2u)) rs[i1] = (unsigned short)ro[1];
                if (!(mvm & 4u)) rs[i2] = (unsigned short)ro[2];
                ep_open = 1; ep_open_gen = pm_gpu_flush_gen(); ep_open_epoch = gv_epoch; ep_open_tss = tss;
                gp3_t0_surv(); n_in++; st_gpu_tri++; gv_tri_n++; PH_ADD(C_GVTRI, 1); GP_LAP(GPL_EMIT); continue;
            }
            ep_n--; ep_open = 0;
            gv_fb[GVR_REFUSE]++; PH_ADD(C_GVFB, 1);
            tri_drop[1]++; n_drop++;
        }
    }
    tri_since_vtx = 1;
    return 1;
}

void nd_geo_units(const uint32_t* u, unsigned n) { /* NATFB: flat geometry units with the arms of nr_geo and the GEOM arm of nr_set (nd_walk.c) */
    NdGs loc, * const s0 = nd_gs, * g = s0; if (!g) { loc = (NdGs){ nd_ap->geom, nd_ap->tss, nd_ap->oml, nd_ap->in.omode_h, nd_ap->b, nd_ap->fogf, nd_ap->in.tex_on, NULL }; g = nd_gs = &loc; } /* NC0B */
    for (const uint32_t* q = u, *e = u + 2u * n; q < e; q += 2) {
        const unsigned id = q[0] >> 24; const u32 a = q[0] & 0xffffffu, b = q[1];
        if (q[0] == ND_NOP_A) continue;
        if (id == ND_FS_END) break;
        if (id == ND_FS_GEOM) { const u32 gm = (g->geom & a) | b; const int z = (gm & G_ZBUFFER) != 0, l = (gm & G_LIGHTING) != 0;
            if (gm == g->geom && pm_gpu_mode_is(z, l)) continue; /* nd_unit_same */
            pm_gbi_cur_op = id; gv_epoch++; g->geom = gm; pm_gpu_set_mode(z, l); continue; } /* nr_set cut, set_geom */
        pm_gbi_cur_op = id;
        if (id == ND_FS_VTX) nd_geom_vtx(a, b, (const NdW2*)q, g->geom, g->tss);
        else { tri_prep_ok = 0; draw_tri(a); if (id == ND_FS_TRI2) draw_tri(b); } }
    nd_gs = s0; /* NC0B */
    if (__builtin_expect(pm_walk_dbg & WD_PH, 0)) pm_gpu_ndt_cls(-1); }
void nd_geom_vtx(u32 w0, u32 w1, const NdW2* list, uint32_t geom, uint32_t tss) { /* G_VTX: the vertex load (cut from nd_walk.c, GM-2); NC0B: geom and tss of the unit */
    unsigned gv_t0 = gp_on() ? pm_ticks() : 0;
    nd_vtx_pend_n = 0u; /* ITEMFX1: a load replaces the record of a native draw */
    ctr_live = 0; /* BTLUI3: a load ends the trace of the last one */
    unsigned n = (w0 >> 12) & 0xff;
    unsigned v0n = (w0 >> 1) & 0x7f;
    unsigned v0 = (v0n >= n) ? v0n - n : 0;
    Vtx* src = (Vtx*)ptr_of(w1);
    if (src) __builtin_prefetch(src + n); /* H4: the next vertex block */
    if (src && !is_host((u32)src)) {
        nd_bad_vtx(w1, w0, (u32)list);
        src = NULL;
    }
    if (src && pm_interp_repl) { /* INTERP7: the t = 0.5 walk loads the lerped copy of a vertex slot (pm_interp_vfind) */
        const Vtx* r_ = (const Vtx*)pm_interp_vfind(src, n);
        if (r_ != src) { src = (Vtx*)r_; pm_gpu_kc_cut(); }
    }
    if (src && n <= 64) {
        for (unsigned pk = 0; pk < n * 16u; pk += 32u) __builtin_prefetch((const char*)src + pk);
        if (v0 >= 64) n = 0; /* S30: a vertex load that starts past the buffer (garbage list) copied 4 GB */
        else if (v0 + n > 64) n = 64 - v0;
        PH_ADD(C_VTXLOAD, n);
        /* A load at slot 0 starts a new mesh. Later loads in the same
         * list append above it and keep the earlier slots. */
        if (v0 == 0 && tri_since_vtx) {
            memset(vert_live, 0, sizeof vert_live);
            if (!pm_gpu_gv_room(n + 64u)) { extern int ring_need(unsigned nv, unsigned ni); if (ring_need(n + 64u, 384u)) memset(vert_ring, 0xff, sizeof vert_ring); } /* HUDRING: a new mesh wraps the ring chunk (as rectangles do); the slots of the old chunk are void */
        }
        tri_since_vtx = 0;
        int gring0 = -1;
        unsigned gmi = GV_NONE;
        int gv = 0;
        const int lit_ld = (geom & G_LIGHTING) != 0;
        if (n) { /* GV1: a load goes to the ring as it is (GV5: also a lit load, the GPU lights it). A full ring takes the old code. */
            if (lit_ld && !gv_lit_ok()) gv_fb[GVR_LITLOAD]++;
            else {
                gmi = gv_matrix_id(lit_ld);
                if (gmi != GV_NONE) gring0 = pm_gpu_gvtx_load(src, n);
                if (gring0 >= 0) gv = 1; else { gmi = GV_NONE; gv_fb[GVR_RING]++; }
            }
        }
        if (gv) { gv_load_n += n; PH_ADD(C_GVLOAD, n); }
        int gp1_cls = GP1_CROSS;
        unsigned char gp1_p = 0, gp1_kp = 0;
        int gp1_kcls = GP1_CROSS;
        s16 gp1_lo[3] = { 32767, 32767, 32767 }, gp1_hi[3] = { -32768, -32768, -32768 };
        if (gv) {
            for (unsigned j = 0; j < n; j++)
                for (int q = 0; q < 3; q++) {
                    s16 o = src[j].v.ob[q];
                    if (o < gp1_lo[q]) gp1_lo[q] = o;
                    if (o > gp1_hi[q]) gp1_hi[q] = o;
                }
            gp1_cls = gp1_box_class(gp1_lo, gp1_hi, combined, &gp1_p);
            if (pm_tw_on) gp1_kcls = gp1_box_class(gp1_lo, gp1_hi, (const float(*)[4])combined_k, &gp1_kp); /* INTERPB1: the K view of the load */
            if (gp1_cls == GP1_IN) { gp1_ld_in++; gp1_vx_in += n; }
            else if (gp1_cls == GP1_OUT) { gp1_ld_out++; gp1_vx_out += n; }
            else { gp1_ld_cross++; gp1_vx_cross += n; }
        }
        for (unsigned i = 0; i < n; i++) {
            vert_ring[v0 + i] = gring0 >= 0 ? (unsigned short)(gring0 + (int)i) : GV_NONE;
            vert_gmi[v0 + i] = (unsigned short)gmi;
            vert_tss[v0 + i] = tss;
            vert_live[v0 + i] = 1;
            vert_scr[v0 + i] = 0;
            vert_litf[v0 + i] = (u8)(gv && lit_ld ? 1 | ((geom & G_TEXTURE_GEN) ? 2 : 0) : 0);
            if (gv) { /* INTERPB1: the K bits of the vertex: the K class (IN 0, OUT its subset bits, CROSS per vertex under combined_k) */
                unsigned char kb = 0;
                if (pm_tw_on && gp1_kcls == GP1_OUT) kb = gp1_kp;
                else if (pm_tw_on && gp1_kcls == GP1_CROSS) kb = gv_clip_k(&src[i]);
                vert_cbk[v0 + i] = kb;
            } else vert_cbk[v0 + i] = 0;
            if (gv && lit_ld) lit_pending = 1;
            if (gv && gp1_cls == GP1_IN) {
                vert_cb[v0 + i] = 0;
                vert_gvf[v0 + i] = 0;
                continue;
            }
            if (gv && gp1_cls == GP1_OUT) {
                vert_cb[v0 + i] = gp1_p;
                vert_gvf[v0 + i] = 0;
                continue;
            }
            if (gv) { /* GP1 cross: per-vertex product and clip bits */
                const float(*m)[4] = combined;
                float x = (float)src[i].v.ob[0], y = (float)src[i].v.ob[1], z = (float)src[i].v.ob[2];
                float* p = vert_p[v0 + i];
                p[0] = m[0][0] * x + m[1][0] * y + m[2][0] * z + m[3][0];
                p[1] = m[0][1] * x + m[1][1] * y + m[2][1] * z + m[3][1];
                p[2] = m[0][2] * x + m[1][2] * y + m[2][2] * z + m[3][2];
                p[3] = m[0][3] * x + m[1][3] * y + m[2][3] * z + m[3][3];
                vert_cb[v0 + i] = (unsigned char)clip_bits4(p);
                vert_gvf[v0 + i] = 1;
                st_vx++;
                continue;
            }
            vert_gvf[v0 + i] = 3;
        }
        if (__builtin_expect(ctr_on(), 0)) ctr_vtx_log(src, n, v0, gmi, gp1_cls); /* BTLUI3 */
    }
    if (gp_on()) gp_acc[7] += pm_ticks() - gv_t0;
}
