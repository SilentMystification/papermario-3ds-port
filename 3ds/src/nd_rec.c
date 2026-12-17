/* nd_rec.c: the frame stream (DIRECT, plan_direct.md sections 2 and 3). Record side: the game's producers append native commands to the
 * stream of the display context being built (D9: no task list; the game writes no list word outside a list for later).
 * Walker side: nd_stream_run replays one task stream (core 0, pm_frame_walk).
 * Storage: per display context a chain of 32 KB heap chunks, allocated at first use and kept (no per-frame malloc, hw rule 7). The chain of
 * a context is reset when the game starts building that context again (gCurrentDisplayContextIndex changed since the last record), so a
 * stream lives exactly as long as its context (the depth-1 frame push of nd_wq.c keeps it safe). */
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdio.h>
#include "ultra64.h"
#include "variables.h"
#include "pm_port.h"
#include "nd.h"
#include "nd_cmd.h"
#include "nd_op.h"
#include "gbi_custom.h"
#include "nd_api.h"
#include "nd_gtab.h"
#include "nd_lkey.h"
#include "nd_rmdef.h"
#include "nd_ds.h"
#include "nd_msnap.h"
#include "nd_fs.h"
#include "nd_sv.h" /* NSET1 */

extern s32 gCurrentDisplayContextIndex;
void nd_walk_rec_model(const NdW2* q);           /* nd_walk.c: a model record, as the walker's G_PM_REC arm */
void nd_walk_spr(const NdW2* q);                 /* nd_walk.c: a sprite record and its geometry words */
void nd_walk_ent(const NdW2* q, unsigned words); /* nd_walk.c: an entity record (and its G_DL) */
void nd_texrect_run(const uint32_t* p);
int is_host(u32 p);                             /* nd_walk.c: p is in host memory */         /* nd_tex_set.c: a texture rectangle */

#define CH_WORDS (32768u / 4u)
#define CH_MAX 16u
typedef struct { uint32_t* ch[CH_MAX]; unsigned nch, cur; } NdChain;
static NdChain chain[2];
static unsigned ch_wb[2][CH_MAX]; /* CNTFIX: the words written in the chain before chunk i (the tail a jump leaves is not counted) */
static unsigned mm_cg[2]; /* DO1: the build count of each display context stream */
static int rec_ctx = -1;   /* the context of the last record (-1: none yet) */
static uint32_t* wp;       /* write position */
static uint32_t* wend;     /* end of the current chunk, less room for one NDC_JUMP */
static uint32_t* task_head; /* first command of the open task (NULL: no task open) */
static unsigned hw_units;  /* PROF: the most 4-byte words of one context stream (the high-water mark) */
static unsigned ndc_n[NDC_N]; /* PROF: commands recorded per op (relaxed counters: the logic writes, the prof report reads) */
static unsigned ndc_sw;      /* PROF: state ops recorded (native record run units) */
static uint32_t* st_hdr;     /* D4b-3: the header of the open native record run (rec_take clears it: any other record closes the run) */
static uint32_t* st_end;

static __attribute__((cold, noinline)) uint32_t* ch_get(NdChain* c, unsigned i) {
    if (i >= CH_MAX) { pm_log_e("ndc: stream over %u chunks", CH_MAX); pm_fatal_stop("ndc: frame stream full"); }
    if (i >= c->nch) {
        c->ch[i] = (uint32_t*)malloc(CH_WORDS * 4u);
        if (!c->ch[i]) pm_fatal_stop("ndc: no memory for a frame stream chunk");
        c->nch = i + 1u;
    }
    return c->ch[i];
}
static void ch_enter(NdChain* c, unsigned i) {
    c->cur = i;
    if (!i) ch_wb[c - chain][0] = 0u; /* CNTFIX */
    wp = ch_get(c, i);
    wend = wp + CH_WORDS - 2u;
}
/* HWFIX: chunks 0 and 1 of both chains at boot (pm_main.c, before the logic thread). On the O3DS the commit is full after a map load, so a chunk taken in game can fail (ch_get stops the game). */
void nd_rec_reserve(void) {
    for (unsigned k = 0; k < 2u; k++)
        for (unsigned i = chain[k].nch; i < 2u; i++) {
            chain[k].ch[i] = (uint32_t*)malloc(CH_WORDS * 4u);
            if (!chain[k].ch[i]) { pm_log_e("ndc: no memory for stream chunk %u of context %u at boot", i, k); return; }
            chain[k].nch = i + 1u;
        }
}
/* HC4b (plan_hotcode 5.2): the recorder shadow. The recorder drops a typed op that the walker would skip (its old same-test true): per field
 * the value of the last op it wrote and a valid bit. Ops whose skip reads only the walker state they set (othermode L, fog, blend, geometry,
 * light colour) drop while the field is valid; ops whose skip also reads sc_ok and the combine input hash (othermode H, prim, env, texture,
 * combine) drop only while no word op came between (a draw, tile, load or matrix word may change those inputs: sh_sc) and sc_ok is known 1
 * (sc1: after an op that runs or skips with a sync). Every other command, a range mark and a task or context start reset it all (sh_all): the
 * walker state after them is not the recorded one (a model hit or miss, a native draw, a range replayed elsewhere). Core 1 data only. */
static struct {
    uint32_t omh_v, omh_k, oml_v, oml_k;  /* othermode value and the bits it holds */
    uint32_t geom[2], prim[2], tex[2], comb[2], env, fog, blend, lc[9];
    uint16_t lc_ok;                       /* light colour k valid (bit k) */
    uint8_t geom_ok, prim_ok, tex_ok, comb_ok, env_ok, fog_ok, blend_ok, sc1;
} sh;
static void sh_all(void) { memset(&sh, 0, sizeof sh); }
static void sh_sc(void) { sh.omh_k = 0; sh.prim_ok = sh.tex_ok = sh.comb_ok = sh.env_ok = sh.sc1 = 0; }
static int sh_unit(uint32_t* v, uint8_t* ok, const uint32_t* t) {
    if (*ok && v[0] == t[0] && v[1] == t[1]) return 1;
    v[0] = t[0]; v[1] = t[1]; *ok = 1;
    return 0;
}
/* 1: drop the typed op t (the walker would skip it); else the shadow takes it. */
static int sh_drop(const uint32_t* t) {
    const uint32_t a = t[0] & 0xffffffu, b = t[1];
    switch (t[0] >> 24) {
    case ND_FS_OMH: {
        const uint32_t m = nd_op_om_mask(a), sft = a & 0xffu, len = (a >> 8) & 0xffu;
        if (sh.sc1 && !(m & ~sh.omh_k) && !((b ^ sh.omh_v) & m)) return 1;
        sh.omh_v = (sh.omh_v & ~m) | (b & m); sh.omh_k |= m;
        if (sft <= G_MDSFT_CYCLETYPE && sft + len > G_MDSFT_CYCLETYPE) sh.sc1 = 1; /* the setter syncs the combine */
        else sh.tex_ok = sh.comb_ok = 0; /* the combine input hash may differ from the last sync's */
        return 0;
    }
    case ND_FS_OML: {
        const uint32_t m = nd_op_om_mask(a);
        if (!(m & ~sh.oml_k) && !((b ^ sh.oml_v) & m)) return 1;
        sh.oml_v = (sh.oml_v & ~m) | (b & m); sh.oml_k |= m;
        return 0;
    }
    case ND_FS_GEOM: return sh_unit(sh.geom, &sh.geom_ok, t);
    case ND_FS_PRIM: { const int d = sh_unit(sh.prim, &sh.prim_ok, t); sh.sc1 = 1; return d; }
    case ND_FS_TEXTURE: { const int d = sh_unit(sh.tex, &sh.tex_ok, t); sh.sc1 = 1; return d; }
    case ND_FS_COMB: { const int d = sh_unit(sh.comb, &sh.comb_ok, t); sh.sc1 = 1; return d; }
    case ND_FS_ENV:
        sh.sc1 = 1;
        if (sh.env_ok && sh.env == b) return 1;
        sh.env = b; sh.env_ok = 1;
        return 0;
    case ND_FS_FOG:
        if (sh.fog_ok && sh.fog == b) return 1;
        sh.fog = b; sh.fog_ok = 1;
        return 0;
    case ND_FS_BLEND:
        if (sh.blend_ok && sh.blend == b) return 1;
        sh.blend = b; sh.blend_ok = 1;
        return 0;
    case ND_FS_MW:
        if ((a >> 16) == ND_FS_MW_LIGHTCOL) {
            const unsigned k = a & 0xffffu;
            if ((sh.lc_ok >> k & 1u) && !((sh.lc[k] ^ b) & 0xffffff00u)) return 1;
            sh.lc[k] = b; sh.lc_ok |= (uint16_t)(1u << k);
        }
        return 0;
    case ND_FS_RARE: sh.sc1 = 1; return 0;
    case ND_FS_TIMG: case ND_FS_TILE: case ND_FS_TILESIZE: case ND_FS_LOADBLOCK: case ND_FS_LOADTILE: case ND_FS_LOADTLUT:
        sh_sc(); return 0; /* HC4c: a tile, load or image op may change the combine inputs (td[1].valid, dual_on) */
    case ND_FS_VTX: case ND_FS_TRI1: case ND_FS_TRI2: case ND_FS_MTX: case ND_FS_POPMTX:
        sh_sc(); return 0; /* HC4d: a draw or matrix op keeps the walker fields but may change the combine inputs (box_fold_sync, dual_bind) */
    case ND_FS_MOVEMEM: sh_all(); return 0; /* a light or viewport: the walker state after it is not followed */
    case ND_FS_CALL: case ND_FS_RECT: case ND_FS_MISC: sh_all(); return 0; /* HC4d2: a list call, rectangle, image or marker (as the word ops before) */
    default: return 0;
    }
}
/* A typed no-op unit (nd_op.h): a sync, G_SPNOOP, G_NOOP or a RDPHALF word. */
#define IS_NOP(w0) ((w0) == ND_FS_W0(ND_FS_MISC, ND_FS_MISC_NOP << 16))

/* HC4b (W3): the render mode table. Entry i holds the typed ops of nd_rm_dev[i] (nd_rmtab.c, 61 device entries) without the syncs,
 * then ND_FS_END. Built by the recorder at the first record of index i; the frame push publishes it to core 0; never written again. */
uint32_t nd_rm_tab[ND_RM_N][2u * ND_RM_OPS];
uint8_t nd_rm_n[ND_RM_N];
static uint8_t rm_built[ND_RM_N];
__attribute__((cold, noinline)) void nd_rm_build(unsigned i) {
    if (i >= ND_RM_N) return;
    unsigned n = 0, nl = 0;
    const NdNDev* e = i < ND_RM_LISTS ? nd_rm_dev[i] : NULL; /* MODELRM: the render mode lists are device entries (nd_rmtab.c) */
    const uint32_t* lu = e ? nd_lkey_units(e, e, 4096u, &nl) : NULL;
    for (unsigned k = 0; k < nl && n + 1u < ND_RM_OPS; k++) {
        const uint32_t w0 = lu[2u * k], w1 = lu[2u * k + 1u];
        if ((w0 >> 24) == ND_FS_END) break;
        if (IS_NOP(w0)) continue; /* a typed sync or no-op */
        nd_rm_tab[i][2u * n] = w0; nd_rm_tab[i][2u * n + 1u] = w1; /* HC4e4: the device units are typed (gs forms) */
        n++;
    }
    nd_rm_tab[i][2u * n] = ND_FS_W0(ND_FS_END, 0);
    nd_rm_tab[i][2u * n + 1u] = 0;
    nd_rm_n[i] = (uint8_t)n;
    rm_built[i] = 1;
}

/* The context of the build: a new one resets its chain. */
void nd_snap_ctx(void); /* PERF1 */
static uint32_t ew_sv[16]; static const uint32_t* ew_sb; /* NC0F: the segment block memo, as ew_lb */
static NdSnapBind ew_lv[2]; static const NdSnapBind* ew_lb; /* NC0C: the last entry block (core 1 memo), reset with the context */
/* DRAWFIX: a local vertex copy that a custom gfx pre builder draws. The draw takes the state of the model that runs the range (texture,
 * combine, render mode, geometry mode), and core 1 knows that state only at the model record. The builder keeps the entry here, keyed by
 * its range. nd_cg_draws records one draw range per model record, and the record names it (R13 w1). */
#define CGD_N 32u
static struct { const uint32_t* rng; NdNDev d; } cgd[CGD_N];
static unsigned cgd_n;
static uint32_t cg_draw; /* the draw range of the model record that is built now, 0: none */
static const uint32_t* cg_pre; /* the start of the open pre range, NULL: none */
static void rec_ctx_check(void) {
    int x = (int)(gCurrentDisplayContextIndex & 1);
    if (x == rec_ctx) return;
    rec_ctx = x; mm_cg[x]++; /* DO1 */
    ch_enter(&chain[x], 0);
    task_head = NULL;
    st_hdr = NULL;
    sh_all();
    nd_ds_lg_reset(); nd_snap_ctx(); ew_lb = NULL; ew_sb = NULL; /* PERF1; NC0C; NC0F */
    cgd_n = 0; /* DRAWFIX: the pre ranges of this frame are new */
}
/* Room for n words (header and payload): else the chunk ends with NDC_JUMP to the next one. */
static int st_take; /* HC4b: rec_take of a state op (the shadow stays) */
extern unsigned nd_uq_n; extern unsigned char nd_uq_busy; void nd_uq_hole(unsigned w); /* L1Q1 */
static uint32_t* rec_take(unsigned n) { if (nd_uq_n && !nd_uq_busy) nd_uq_hole(1u); /* L1Q1 */
    st_hdr = NULL; /* any record closes the open state run (nd_rec_nr reopens its own) */
    if (!st_take) sh_all(); /* HC4b: any other command resets the shadow */
    if (wp + n > wend) {
        NdChain* c = &chain[rec_ctx];
        uint32_t* j = wp;
        const unsigned wb = ch_wb[rec_ctx][c->cur] + (unsigned)(j + 2 - c->ch[c->cur]); /* CNTFIX: the words of the old chunk, the jump included */
        ch_enter(c, c->cur + 1u);
        ch_wb[rec_ctx][c->cur] = wb;
        j[0] = NDC_HDR(NDC_JUMP, 0, 0);
        j[1] = (uint32_t)(uintptr_t)wp;
    }
    uint32_t* p = wp;
    wp += n;
    {
        unsigned used = chain[rec_ctx].cur * CH_WORDS + (unsigned)(wp - chain[rec_ctx].ch[chain[rec_ctx].cur]);
        if (used > hw_units) hw_units = used;
    }
    return p;
}
/* CNTFIX: the words of the stream up to p, counted over the chunks. A range that crosses a chunk counts its words, not the heap distance of two chunks. */
static unsigned wpos(uint32_t p) { for (unsigned k = 0; k < 2u; k++) for (unsigned i = 0; i < chain[k].nch; i++) { const uint32_t s = (uint32_t)(uintptr_t)chain[k].ch[i]; if (p - s < CH_WORDS * 4u) return ch_wb[k][i] + ((p - s) >> 2); } return 0u; }
unsigned nd_wdiff(uint32_t a, uint32_t b) { return wpos(b) - wpos(a); } /* CNTFIX: the words of the range a..b */
void nd_snap_task(void); /* NAT2J: nd_snap.c */
static void task_open(void) {
    rec_ctx_check();
    if (!task_head) { task_head = wp; sh_all(); nd_snap_task(); } /* NAT2J */
}
static unsigned char rnr_d; unsigned nd_rnr_n; /* PROF2: nd_rec_nr depth and calls (L1PH0: moved up) */
unsigned nd_uqr[7], nd_uqc; static unsigned uq_run; /* L1PH0: units of the runs by length 1, 2-3, 4-7, 8-15, 16-31, 32-63, 64+, and the run ends. A run = depth-0 nd_rec_nr calls between two depth-0 rec_open calls */
static __attribute__((noinline)) void uq_cut(void) { const unsigned b = 31u - (unsigned)__builtin_clz(uq_run); nd_uqr[b < 6u ? b : 6u] += uq_run; nd_uqc++; uq_run = 0; }
#define UQ_N 128u /* L1Q1: setter units held before the recorder runs them (1 KB) */
static uint32_t uq[2u * UQ_N]; unsigned nd_uq_n, nd_uq_holes; unsigned char nd_uq_busy; static void rec_nr0(uint32_t w0, uint32_t w1); unsigned pm_frame_count(void);
void nd_uq_sync(void) { if (!nd_uq_n || nd_uq_busy) return; nd_uq_busy = 1; const unsigned n = nd_uq_n; for (unsigned k = 0; k < n; k++) rec_nr0(uq[2u * k], uq[2u * k + 1u]); nd_uq_n = 0; nd_uq_busy = 0; } /* L1Q1 */
void nd_rec_q(uint32_t w0, uint32_t w1) { if (nd_uq_busy) { rec_nr0(w0, w1); return; } uq[2u * nd_uq_n] = w0; uq[2u * nd_uq_n + 1u] = w1; if (++nd_uq_n == UQ_N) nd_uq_sync(); } /* L1Q1 */
__attribute__((cold, noinline)) void nd_uq_hole(unsigned w) { static unsigned m; nd_uq_holes++; if (!(m >> w & 1u)) { m |= 1u << w; pm_log_evt("uqhole f%u w%u", pm_frame_count(), w); } } /* L1Q1 */
static void rec_open(void) { nd_uq_sync(); if (uq_run && !rnr_d) uq_cut(); task_open(); } /* DEL3C1; L1PH0: an entry ends the unit run; L1Q1: the queued units run first */
static __attribute__((cold, noinline)) void model_bad(unsigned words) {
    pm_log_e("ndc: model record of %u words (most %u)", words, G_PM_REC_WORDS + ND_REC_AUX_MAX);
    pm_fatal_stop("ndc: model record too long");
}
/* HC4c (W4): the payload holds typed ops: the panner tile sizes (R9, R10) and the R13 words. R13 w0 is the count of typed units.
 * HC4e4: the producer macros (nd_gbi.h) type every unit, so the payload is copied as it is.
 * R13NOP: the R13 syncs (typed ND_FS_MISC_NOP units) are dropped here; the count q[26] is the kept units. */
/* NST2b: one typed unit into the core 1 state (nd_ds_apply), its ND_FS_CALL list (depth 1) and the NST3 ep rule. The model record
 * (nd_rec_model) and the stream units (nd_rec_nr) both call it. */
void nd_ds_unit(NdDs* s, uint32_t w0, uint32_t w1) { nd_uq_sync(); /* L1Q1 */
    nd_ds_apply(s, w0, w1); /* NST1: the core 1 draw state follows the units (core 0 does not read it) */
}
void nd_msnap_rec(uint32_t* p, unsigned units); /* NREC1A: nd_msnap.c, weak below */
/* DO1: the model record memo (core 1). An unchanged model copies the stream block of its last step. Entry: the key (geometry R12 w0, R0 w0), a 64 bit hash of
 * every input (the record words with the matrix pointers left out, the model snap before, the scalar region and the lights of nd_ds, the decision inputs,
 * both load rings in logical order, the Lightsn bytes, the pointed words of R4 and the R0 unit list), the block pointer in the stream of the other display
 * context (valid while that context is not built again: mm_cg), and the delta of nd_ds (changed words and ring words, ring counter steps). The census
 * (drec frames) builds the copy on a hit and compares it with the real block and the real nd_ds (log `mmemo f<n> diff ...`). */
unsigned pm_frame_count(void);
void nd_snap_sv(uint32_t o[4]); /* nd_snap.c: sn_leg, sn_pat, sn_mode5, sn_vprim */
#define MM_N 256u /* slots: open addressing, linear probe of MM_PROBE */
#define MM_PROBE 8u
#define MM_D 32u /* changed words per entry (nd_ds words and ring words); above it the model stores no entry */
#define MM_LW ((unsigned)(sizeof(((NdTst*)0)->ldrec[0]) / 4u))
#define MM_BW ((unsigned)(sizeof(((NdTst*)0)->blk[0]) / 4u))
#define MM_RW (4u * MM_LW + 4u * MM_BW) /* the words of both load rings */
#define MM_NDW ((unsigned)(sizeof(NdDs) / 4u))
typedef struct MmEnt {
    uint32_t kg, k0, h0, h1, cg; const uint32_t* blk;
    uint16_t keep, nd; uint8_t ctx, ok; int16_t cl, cb;
    uint16_t di[MM_D]; uint32_t dv[MM_D]; /* di < MM_NDW: a word of nd_ds; else a word of the rings (logical order of the phase before) */
} MmEnt;
static MmEnt* mm_t; static unsigned mm_tried, mm_tg, mm_tog, mm_models, mm_hits, mm_skip, mm_diffs, mm_wc[40], mm_sf;
static NdDs mm_b; static uint32_t mm_h[2];
static unsigned mm_tk[4], mm_tc[4], mm_tm[4], mm_tp[4]; /* mm_tp: miss path parts: 0 copy and header, 1 nd_ds_model, 2 snap and key, 3 mm_done */
#define MM_BLK (2u + 2u * (G_PM_REC_WORDS + ND_REC_AUX_MAX) + 2u + 2u * ND_MSNAP_U)
static uint32_t mm_scr[MM_BLK];
#define MM_NS 12u
static uint32_t mm_sp[MM_NS], mm_sk[MM_N][MM_NS]; static uint8_t mm_sk_ok[MM_N]; static unsigned mm_ws[MM_NS + 1u], mm_wn; static int mm_cen;
#define MM_SW 70u
static uint32_t mm_snw[MM_SW], mm_skw[MM_N][MM_SW], mm_rcw[28], mm_rkw[MM_N][28]; static unsigned mm_wsn[MM_SW], mm_wrc[28]; /* census: the snap words and the record words of the probe and of the stored entry */
void nd_mmemo_log(void) {
    unsigned used = 0, ok = 0, nds = 0, ndmax = 0, blkw = 0;
    if (mm_t) for (unsigned i = 0; i < MM_N; i++) { const MmEnt* e = &mm_t[i]; if (!e->blk) continue; used++; if (e->ok) { ok++; nds += e->nd; if (e->nd > ndmax) ndmax = e->nd; blkw += 2u + 2u * (G_PM_REC_WORDS + e->keep) + 2u + 2u * ND_MSNAP_U; } }
    pm_log_evt("mmemo f%u models %u hits %u", pm_frame_count(), mm_models, mm_hits);
    pm_log_evt("mmemo miss parts hdr %u nd_ds_model %u snap_key %u done %u", mm_tp[0], mm_tp[1], mm_tp[2], mm_tp[3]);
    pm_log_evt("mmemo ticks find %u/%u hit %u/%u miss %u/%u nomemo %u/%u words %u %u", mm_tk[0], mm_tc[0], mm_tk[1], mm_tc[1], mm_tk[2], mm_tc[2], mm_tk[3], mm_tc[3], mm_tm[2], mm_tm[3]);
    { char o[400]; int n = 0; for (unsigned i = 0; i < 34u; i++) if (mm_wc[i]) n += snprintf(o + n, sizeof o - (unsigned)n, " %u:%u", i, mm_wc[i]); pm_log_evt("mmemo why%s", o); }
    pm_log_evt("mmemo store fail delta %u", mm_sf);
    { char o[700]; int n = 0; for (unsigned i = 0; i < MM_SW; i++) if (mm_wsn[i]) n += snprintf(o + n, sizeof o - (unsigned)n, " %u:%u", i, mm_wsn[i]); pm_log_evt("mmemo snapw%s", o); n = 0; for (unsigned i = 0; i < 28u; i++) if (mm_wrc[i]) n += snprintf(o + n, sizeof o - (unsigned)n, " %u:%u", i, mm_wrc[i]); pm_log_evt("mmemo recw%s", o); }
    { char o[200]; int n = 0; for (unsigned i = 0; i <= MM_NS; i++) n += snprintf(o + n, sizeof o - (unsigned)n, " %u", mm_ws[i]); pm_log_evt("mmemo sect n %u differ (rec r13 snap conv ltn ltd m1v sv rings lights comb list none)%s", mm_wn, o); }
    pm_log_evt("mmemo hashwords rings %u snap %u lights %u rec %u", MM_RW, (unsigned)(sizeof(NdMSnap) / 4u), (unsigned)(sizeof(Lightsn) / 4u), 2u * G_PM_REC_WORDS);
    pm_log_evt("mmemo offsets tst1 %u td %u conv_k4 %u fog_fm %u lt %u lt_n %u lk %u vp_sx %u tm %u m1v %u size %u", (unsigned)offsetof(NdDs, w.tst1), (unsigned)offsetof(NdDs, w.td), (unsigned)offsetof(NdDs, conv_k4), (unsigned)offsetof(NdDs, fog_fm), (unsigned)offsetof(NdDs, lt), (unsigned)offsetof(NdDs, lt_n), (unsigned)offsetof(NdDs, lk), (unsigned)offsetof(NdDs, vp_sx), (unsigned)offsetof(NdDs, tm), (unsigned)offsetof(NdDs, m1v), (unsigned)sizeof(NdDs));
    pm_log_evt("mmemo slots used %u ok %u of %u, hits per ok slot %u, delta words mean %u max %u, block words mean %u, ent %u B, table %u B", used, ok, MM_N, ok ? mm_hits / ok : 0u, ok ? nds / ok : 0u, ndmax, ok ? blkw / ok : 0u, (unsigned)sizeof(MmEnt), (unsigned)(MM_N * sizeof(MmEnt)));
    pm_log_evt("mmemo mem %u ent %u skip %u diff %u", (unsigned)(MM_N * sizeof(MmEnt)), (unsigned)sizeof(MmEnt), mm_skip, mm_diffs);
}
#define MM_I0 ((unsigned)((offsetof(NdDs, tm) + offsetof(NdTexM, ldrec_n)) / 4u))
#define MM_I1 ((unsigned)((offsetof(NdDs, tm) + offsetof(NdTexM, blk_n)) / 4u))
#define MM_L0 ((unsigned)((offsetof(NdDs, w.tst1) + offsetof(NdTst, ldrec)) / 4u))
#define MM_L1E ((unsigned)((offsetof(NdDs, w.tst1) + offsetof(NdTst, blk) + sizeof(((NdTst*)0)->blk)) / 4u))
static inline int mm_ringw(unsigned i) { return i == MM_I0 || i == MM_I1 || (i >= MM_L0 && i < MM_L1E); } /* words of nd_ds the word delta leaves out: the rings and their counters */
static void mm_ring_get(const NdDs* s, unsigned pl, unsigned pb, uint32_t* rw) { for (unsigned i = 0; i < 4u; i++) { memcpy(rw + i * MM_LW, &s->w.tst1.ldrec[(pl + i) & 3u], 4u * MM_LW); memcpy(rw + 4u * MM_LW + i * MM_BW, &s->w.tst1.blk[(pb + i) & 3u], 4u * MM_BW); } }
static inline void mm_mix(uint32_t* h, uint32_t v) { h[0] = (h[0] ^ v) * 16777619u; h[1] = (h[1] + v) * 2246822519u; h[1] ^= h[1] >> 15; }
static void mm_mixn(uint32_t* h, const void* p, unsigned n) { const uint32_t* w = (const uint32_t*)p; for (unsigned i = 0; i < n; i++) mm_mix(h, w[i]); }
static int mm_lights(const uint32_t* r) { return r[7] && r[4] <= 7u; }
/* DESYNC census (effcen): one hash per input section, to name the section that differs between a probe and the stored entry of the same model. Sections: 0 record words, 1 R13 units,
 * 2 model snap, 3 nd_ds conv..lt, 4 prim_z tex_on fill lt_n, 5 lights of nd_ds, 6 m1v tail, 7 snap_sv, 8 rings, 9 lights of the record, 10 combine word, 11 bind list. */
static __attribute__((cold, noinline)) void mm_sections(const uint32_t* r, unsigned words, unsigned keep) {
    uint32_t h[MM_NS][2]; static NdMSnap m; const uint32_t* d = (const uint32_t*)&nd_ds;
    for (unsigned i = 0; i < MM_NS; i++) { h[i][0] = 2166136261u; h[i][1] = 0x9e3779b9u; }
    mm_mix(h[0], keep);
    for (unsigned k = 0; k < 2u * G_PM_REC_WORDS; k++) { if (k == 5u || k == 26u) continue; mm_mix(h[0], (k == 16u || k == 17u) ? (uint32_t)(r[k] != 0u) : k == 3u ? (r[3] & 0x100u) : ((k == 12u && (r[6] & 4u)) || (k == 13u && (r[6] & 8u))) ? 0u : r[k]); }
    for (unsigned k = G_PM_REC_WORDS; k < words; k++) if (!IS_NOP(r[2 * k])) { mm_mix(h[1], r[2 * k]); mm_mix(h[1], r[2 * k + 1]); }
    nd_msnap_take(&nd_ds, &m); { const uint32_t* mw = (const uint32_t*)&m; for (unsigned k = 0; k < (unsigned)(sizeof m / 4u); k++) mm_mix(h[2], ((k == 1u && (r[6] & 4u)) || (k == 13u && (r[6] & 8u))) ? 0u : mw[k]); } memcpy(mm_snw, &m, sizeof(m) < sizeof mm_snw ? sizeof m : sizeof mm_snw); for (unsigned k = 0; k < 28u; k++) mm_rcw[k] = r[k];
    mm_mixn(h[3], d + offsetof(NdDs, conv_k4) / 4u, (unsigned)((offsetof(NdDs, lt) - offsetof(NdDs, conv_k4)) / 4u));
    mm_mix(h[4], nd_ds.w.prim_z); mm_mix(h[4], (uint32_t)nd_ds.w.tex_on); mm_mix(h[4], nd_ds.w.fill); mm_mix(h[4], nd_ds.lt_n);
    mm_mixn(h[5], d + offsetof(NdDs, lt) / 4u, (unsigned)((offsetof(NdDs, lt_n) - offsetof(NdDs, lt)) / 4u));
    mm_mixn(h[6], d + offsetof(NdDs, m1v) / 4u, (unsigned)((sizeof(NdDs) - offsetof(NdDs, m1v)) / 4u));
    { uint32_t sv[4]; nd_snap_sv(sv); mm_mixn(h[7], sv, 4u); }
    { const unsigned pl = nd_ds.tm.ldrec_n, pb = nd_ds.tm.blk_n;
      for (unsigned i = 0; i < 4u; i++) mm_mixn(h[8], &nd_ds.w.tst1.ldrec[(pl + i) & 3u], MM_LW);
      for (unsigned i = 0; i < 4u; i++) mm_mixn(h[8], &nd_ds.w.tst1.blk[(pb + i) & 3u], MM_BW); }
    if (mm_lights(r)) mm_mixn(h[9], (const void*)(uintptr_t)r[7], (unsigned)(sizeof(Lightsn) / 4u));
    if (r[9]) mm_mixn(h[10], (const void*)(uintptr_t)r[9], 2u);
    if (!keep && r[1]) { const uint32_t* u = (const uint32_t*)(uintptr_t)r[1]; unsigned n = 0; for (; (u[0] >> 24) != ND_FS_END; u += 2, n++) { mm_mix(h[11], u[0]); mm_mix(h[11], u[1]); } mm_mix(h[11], n); }
    for (unsigned i = 0; i < MM_NS; i++) mm_sp[i] = h[i][0] ^ h[i][1];
}
/* The 64 bit hash of every input of the record (mm_h). */
static void mm_hash(const uint32_t* r, unsigned words, unsigned keep) {
    uint32_t h[2] = { 2166136261u, 0x9e3779b9u }; static NdMSnap m;
    mm_mix(h, keep);
    for (unsigned k = 0; k < 2u * G_PM_REC_WORDS; k++) { if (k == 5u || k == 26u) continue; mm_mix(h, (k == 16u || k == 17u) ? (uint32_t)(r[k] != 0u) : k == 3u ? (r[3] & 0x100u) : ((k == 12u && (r[6] & 4u)) || (k == 13u && (r[6] & 8u))) ? 0u : r[k]); } /* DESYNC: the prim and env words are no input when the record sets that colour (a hit sets it again, mm_fast). R2 w1 and R8 point into the display context. DESYNC: R1 w1 (slot, matrix version) is matrix bookkeeping, as in nd_mkey_a: only the static flag (bit 8) is an input; a hit copies the new word (mm_fast), so a moving model hits */
    for (unsigned k = G_PM_REC_WORDS; k < words; k++) if (!IS_NOP(r[2 * k])) { mm_mix(h, r[2 * k]); mm_mix(h, r[2 * k + 1]); }
    nd_msnap_take(&nd_ds, &m); { const uint32_t* mw = (const uint32_t*)&m; for (unsigned k = 0; k < (unsigned)(sizeof m / 4u); k++) mm_mix(h, ((k == 1u && (r[6] & 4u)) || (k == 13u && (r[6] & 8u))) ? 0u : mw[k]); } /* DESYNC: snap words 1 (prim) and 13 (env colour) are overwritten by the record's colour units */
    { const uint32_t* d = (const uint32_t*)&nd_ds;
      mm_mixn(h, d + offsetof(NdDs, conv_k4) / 4u, (unsigned)((offsetof(NdDs, lt) - offsetof(NdDs, conv_k4)) / 4u));
      mm_mix(h, nd_ds.w.prim_z); mm_mix(h, (uint32_t)nd_ds.w.tex_on); mm_mix(h, nd_ds.w.fill); mm_mix(h, nd_ds.lt_n);
      mm_mixn(h, d + offsetof(NdDs, lt) / 4u, (unsigned)((offsetof(NdDs, lt_n) - offsetof(NdDs, lt)) / 4u)); }
    mm_mixn(h, (const uint32_t*)&nd_ds + offsetof(NdDs, m1v) / 4u, (unsigned)((sizeof(NdDs) - offsetof(NdDs, m1v)) / 4u)); /* m1v, m1w, m1h and the flag bytes (zslot, sc_lost, sc_dirty): the delta writes whole words */
    { uint32_t sv[4]; nd_snap_sv(sv); mm_mixn(h, sv, 4u); }
    { const unsigned pl = nd_ds.tm.ldrec_n, pb = nd_ds.tm.blk_n; /* DESYNC: the rings in logical order, hashed in place (the order of mm_ring_get) */
      for (unsigned i = 0; i < 4u; i++) mm_mixn(h, &nd_ds.w.tst1.ldrec[(pl + i) & 3u], MM_LW);
      for (unsigned i = 0; i < 4u; i++) mm_mixn(h, &nd_ds.w.tst1.blk[(pb + i) & 3u], MM_BW); }
    if (mm_lights(r)) mm_mixn(h, (const void*)(uintptr_t)r[7], (unsigned)(sizeof(Lightsn) / 4u));
    if (r[9]) mm_mixn(h, (const void*)(uintptr_t)r[9], 2u);
    if (!keep && r[1]) { const uint32_t* u = (const uint32_t*)(uintptr_t)r[1]; unsigned n = 0; for (; (u[0] >> 24) != ND_FS_END; u += 2, n++) { mm_mix(h, u[0]); mm_mix(h, u[1]); } mm_mix(h, n); }
    mm_h[0] = h[0]; mm_h[1] = h[1];
}
/* The delta of nd_ds (mm_b before, nd_ds after) into the entry; a delta over MM_D words stores no entry. */
static __attribute__((cold, noinline)) void mm_store(MmEnt* e, const uint32_t* r, unsigned keep, uint32_t* p) {
    e->ok = 0; e->kg = r[24]; e->k0 = r[0]; e->h0 = mm_h[0]; e->h1 = mm_h[1]; e->keep = (uint16_t)keep; e->blk = p; e->ctx = (uint8_t)rec_ctx; e->cg = mm_cg[rec_ctx];
    const uint32_t* b = (const uint32_t*)&mm_b; const uint32_t* a = (const uint32_t*)&nd_ds; unsigned n = 0;
    for (unsigned i = 0; i < MM_NDW; i++) if (!mm_ringw(i) && a[i] != b[i]) { if (n >= MM_D) { mm_sf++; return; } e->di[n] = (uint16_t)i; e->dv[n] = a[i]; n++; }
    { uint32_t rb[MM_RW], ra[MM_RW]; const unsigned pl = mm_b.tm.ldrec_n, pb = mm_b.tm.blk_n; mm_ring_get(&mm_b, pl, pb, rb); mm_ring_get(&nd_ds, pl, pb, ra);
      for (unsigned i = 0; i < MM_RW; i++) if (ra[i] != rb[i]) { if (n >= MM_D) { mm_sf++; return; } e->di[n] = (uint16_t)(MM_NDW + i); e->dv[n] = ra[i]; n++; } }
    e->nd = (uint16_t)n; e->cl = (int16_t)(nd_ds.tm.ldrec_n - mm_b.tm.ldrec_n); e->cb = (int16_t)(nd_ds.tm.blk_n - mm_b.tm.blk_n); e->ok = 1;
}
/* A hit: the after state of the model from the entry into s (s is equal to the state before of the entry in every input). */
static void mm_apply(NdDs* s, const MmEnt* e) {
    uint32_t* d = (uint32_t*)s; const unsigned pl = s->tm.ldrec_n, pb = s->tm.blk_n;
    for (unsigned i = 0; i < e->nd; i++) { /* DESYNC: a ring word is written in place (logical entry k of the ring is slot (counter + k) & 3), no copy of both rings */
        const unsigned x = e->di[i];
        if (x < MM_NDW) d[x] = e->dv[i];
        else if (x - MM_NDW < 4u * MM_LW) { const unsigned r = x - MM_NDW; ((uint32_t*)&s->w.tst1.ldrec[(pl + r / MM_LW) & 3u])[r % MM_LW] = e->dv[i]; }
        else { const unsigned r = x - MM_NDW - 4u * MM_LW; ((uint32_t*)&s->w.tst1.blk[(pb + r / MM_BW) & 3u])[r % MM_BW] = e->dv[i]; }
    }
    s->tm.ldrec_n = pl + (unsigned)(int)e->cl; s->tm.blk_n = pb + (unsigned)(int)e->cb;
}
static __attribute__((cold, noinline)) void mm_diff(const char* what, unsigned at) { if (mm_diffs++ < 16u) pm_log_evt("mmemo f%u diff %s %u", pm_frame_count(), what, at); }
static MmEnt* mm_find(const uint32_t* r, unsigned words, unsigned keep, unsigned* hit) {
    *hit = 0;
    if (mm_tg != nd_tex_gen()) { mm_tg = nd_tex_gen(); if (mm_t) memset(mm_t, 0, MM_N * sizeof *mm_t); memset(mm_sk_ok, 0, sizeof mm_sk_ok); }
    if (!mm_t) { if (mm_tried) return NULL; mm_tried = 1; mm_t = (MmEnt*)calloc(MM_N, sizeof *mm_t); if (!mm_t) return NULL; }
    mm_hash(r, words, keep);
    if (mm_cen) mm_sections(r, words, keep);
    const unsigned h0 = (((r[24] * 2654435761u) ^ (r[0] * 2246822519u)) >> 24) & (MM_N - 1u); MmEnt* v = NULL; unsigned wk = 0;
    for (unsigned k = 0; k < MM_PROBE; k++) {
        MmEnt* const e = &mm_t[(h0 + k) & (MM_N - 1u)];
        if (!e->blk) { if (!v) v = e; break; }
        if (e->ok && e->kg == r[24] && e->k0 == r[0]) {
            if (e->cg != mm_cg[e->ctx]) { mm_wc[0]++; wk = 1; } /* a block of this step stays intact in its context: it is a valid source too */
            else if (e->h0 == mm_h[0] && e->h1 == mm_h[1] && e->keep == keep) { *hit = 1; return e; }
            else { mm_wc[e->keep != keep ? 1u : 32u]++; wk = 1;
                   if (mm_cen && e->keep == keep) { const unsigned ix = (unsigned)(e - mm_t); if (mm_sk_ok[ix]) { unsigned dn = 0; mm_wn++; for (unsigned q = 0; q < MM_NS; q++) if (mm_sk[ix][q] != mm_sp[q]) { mm_ws[q]++; dn++; } for (unsigned q = 0; q < MM_SW; q++) if (mm_skw[ix][q] != mm_snw[q]) mm_wsn[q]++; for (unsigned q = 0; q < 28u; q++) if (mm_rkw[ix][q] != mm_rcw[q]) mm_wrc[q]++; if (!dn) mm_ws[MM_NS]++; } } }
        }
        if (!v && (!e->ok || e->cg != mm_cg[e->ctx])) v = e; /* an entry whose block is gone (its context was built again) or that failed to store */
    }
    if (!wk) mm_wc[33]++;
    return v ? v : &mm_t[(h0 + (mm_tog++ & (MM_PROBE - 1u))) & (MM_N - 1u)];
}
/* The census of a hit: the copy of the last block and the nd_ds delta against the real ones. */
static __attribute__((cold, noinline)) void mm_census(MmEnt* e, const uint32_t* r, unsigned keep, const uint32_t* p) {
    const unsigned nw = 2u + 2u * (G_PM_REC_WORDS + keep) + 2u + 2u * ND_MSNAP_U;
    memcpy(mm_scr, e->blk, nw * 4u); mm_scr[2 + 3] = r[3]; mm_scr[2 + 12] = r[12]; mm_scr[2 + 13] = r[13]; mm_scr[2 + 5] = r[5]; mm_scr[2 + 16] = r[16]; mm_scr[2 + 17] = r[17];
    mm_scr[1] = nd_mkey_a(mm_scr + 2); mm_scr[2u + 2u * (G_PM_REC_WORDS + keep) + 1u] = (uint32_t)(uintptr_t)(p + nw);
    if (r[6] & 12u) { const unsigned o = 2u + 2u * (G_PM_REC_WORDS + keep) + 2u; mm_scr[o + 1] = p[o + 1]; mm_scr[o + 13] = p[o + 13]; for (unsigned i = 20; i < 28u; i++) mm_scr[o + i] = p[o + i]; } /* DESYNC: the snap words a hit refreshes from the state (prim, env, the decision words) are not compared here */
    for (unsigned i = 0; i < nw; i++) if (mm_scr[i] != p[i]) { mm_diff("blk", i); break; }
    mm_apply(&mm_b, e);
    if (r[6] & 4u) { mm_b.w.prim = r[12]; mm_b.w.prim_lod = 0; }
    if (r[6] & 8u) mm_b.w.envc = r[13];
    const uint32_t* a = (const uint32_t*)&nd_ds; const uint32_t* b = (const uint32_t*)&mm_b; unsigned nb = 0; for (unsigned i = 0; i < MM_NDW && nb < 4u; i++) if (a[i] != b[i]) { mm_diff("ds", i * 4u); nb++; }
}
void nd_snap_dec_only(void); int pm_drec_now(void);
/* Step 2: the hit writes the copy of the last block (the record words R2 w1 and R8 from the new record) and the after state of nd_ds; the decision call stays. */
static void mm_fast(const MmEnt* e, uint32_t* p, const uint32_t* r, unsigned keep) {
    const unsigned nw = 2u + 2u * (G_PM_REC_WORDS + keep) + 2u + 2u * ND_MSNAP_U;
    nd_msnap_pre(&nd_ds); /* DESYNC: the state before, for the key words of the refreshed snap */
    memcpy(p, e->blk, nw * 4u); p[2 + 3] = r[3]; p[2 + 5] = r[5]; p[2 + 16] = r[16]; p[2 + 17] = r[17]; p[2 + 12] = r[12]; p[2 + 13] = r[13];
    p[1] = nd_mkey_a(p + 2); p[2u + 2u * (G_PM_REC_WORDS + keep) + 1u] = (uint32_t)(uintptr_t)(p + nw);
    mm_apply(&nd_ds, e);
    if (r[6] & 12u) { /* DESYNC: the colour units of the record again (the entry may hold the colours of another frame), then the snap after the record from the state */
        if (r[6] & 4u) { nd_ds.w.prim = r[12]; nd_ds.w.prim_lod = 0; } /* the value part of ds_apply; its sync flags are in the delta (the model ends with sc_lost set) */
        if (r[6] & 8u) nd_ds.w.envc = r[13];
        nd_snap_dec_only(); nd_msnap_rec(p, G_PM_REC_WORDS + keep); return;
    }
    nd_snap_dec_only();
}
static void mm_done(MmEnt* e, const uint32_t* r, unsigned keep, uint32_t* p, unsigned hit) {
    mm_models++;
    if (hit) { mm_hits++; mm_census(e, r, keep, p); e->blk = p; e->ctx = (uint8_t)rec_ctx; e->cg = mm_cg[rec_ctx]; }
    else { mm_store(e, r, keep, p); if (mm_cen) { const unsigned ix = (unsigned)(e - mm_t); memcpy(mm_sk[ix], mm_sp, sizeof mm_sp); memcpy(mm_skw[ix], mm_snw, sizeof mm_snw); memcpy(mm_rkw[ix], mm_rcw, sizeof mm_rcw); mm_sk_ok[ix] = 1; } }
}
void nd_rec_ndev(const NdNDev* e) { /* NTABFIND: a copy (nd_gtab.h); NAT5T: its units as a raw alt range at rec[10], rec[11] */
    uint32_t rec[2u * ND_NDEV_REC_UNITS]; nd_ndev_pack(rec, e, (uint32_t)(uintptr_t)__builtin_return_address(0)); nd_rec_ew(&nd_ds); /* NC0B */ nd_snap_alt(&nd_ds, 0); /* BOX1: the snap of this draw (a copy snap, as nd_cg_draws) in front of the record; the record keeps the arm (napi_s). Without it the draw ran with the state of the draw before: no snap armed (nd_ndev_rec saw arm 0), no render state applied */ nd_rec_napi_s(nd_ndev_rec, rec, ND_NDEV_REC_UNITS);
    uint32_t* const pay = nd_rec_last_pay(); uint32_t* const br = nd_alt_open(); nd_alt_raw_on = 1;
    nd_ds_units(nd_alt_scr_on(), e, e->u, e->nu);
    nd_alt_raw_on = 0; nd_alt_scr_off(); nd_alt_close(br, pay + 10); pay[9] = (uint32_t)(uintptr_t)nd_alt_et_end(pay[11]); /* NAT5T: the entity copy, as nd_rec_ntab pay[5] */ }
void nd_rec_vcopy(const NdNDev* e) { /* DRAWFIX, mdl_draw_vertex_copy */
    if (!cg_pre) { nd_rec_ndev(e); return; }
    if (cgd_n >= CGD_N) { static unsigned n; if (n++ < 4u) pm_log_e("ndc: more than %u vertex copy draws in one frame", CGD_N); return; }
    cgd[cgd_n].rng = cg_pre; cgd[cgd_n].d = *e; cgd_n++;
}
/* DRAWFIX: nd_ds_model calls this with nd_ds at the point of the pre range. The snap in front gives core 0 the model state at the vertex
 * loads. ntri 0 keeps the draw off the entity path: its pool segments take no snap, and the copy has new vertices in every frame. */
void nd_cg_draws(const uint32_t* rng) {
    unsigned i = 0;
    while (i < cgd_n && cgd[i].rng != rng) i++;
    if (i == cgd_n) return;
    rec_open(); uint32_t* const br = rec_take(2); br[0] = NDC_HDR(NDC_JUMP, 0, 0); br[1] = 0u;
    cg_draw = (uint32_t)(uintptr_t)nd_rec_mark();
    for (; i < cgd_n; i++) {
        if (cgd[i].rng != rng) continue;
        NdNDev d = cgd[i].d; d.ntri = 0;
        nd_snap_alt(&nd_ds, 0);
        nd_rec_ndev(&d);
    }
    nd_rec_end();
    br[1] = (uint32_t)(uintptr_t)nd_rec_mark();
}
/* DESYNC census (switch effcen): ticks and counts of the model record by path: 0 memo find (hash and probe), 1 hit copy, 2 full path of a miss, 3 full path with no memo. nd_mmemo_log prints them. */
__attribute__((weak)) unsigned pm_ticks(void); __attribute__((weak)) int pm_effcen_on(void); /* weak: the host scripts link nd_rec.c without it */
void nd_rec_model(const void* rec, unsigned words) {
    static int ecen = -1; if (ecen < 0) { ecen = pm_effcen_on ? pm_effcen_on() : 0; mm_cen = ecen; }
    unsigned T0 = ecen ? pm_ticks() : 0u;
    NDT_B(tq); /* PROF2: core 1 model record class */
    if (words > G_PM_REC_WORDS + ND_REC_AUX_MAX) model_bad(words);
    { const unsigned rmi = (((const uint32_t*)rec)[0] >> 16) & 0xffu; if (rmi < ND_RM_N && !rm_built[rmi]) nd_rm_build(rmi); } /* HC4b: W3 */
    const uint32_t* r = (const uint32_t*)rec; unsigned keep = 0;
    for (unsigned k = G_PM_REC_WORDS; k < words; k++) if (!IS_NOP(r[2 * k])) keep++; /* R13NOP: a typed sync is not an R13 op */
    rec_open(); uint32_t* p = rec_take(2u + 2u * (G_PM_REC_WORDS + keep) + 2u + 2u * ND_MSNAP_U); /* NREC1B: room for the jump and the model snap */ ndc_n[NDC_MODEL]++;
    const int mmc = !r[22] && !r[23] && !nd_ds_lg_on(); MmEnt* me = NULL; unsigned mh = 0; /* DO1: a record with a custom gfx range has no memo; POND1: nor a record inside an open unit log (a hit writes nd_ds with no lg_put, so nd_ds_range misses its units) */
    if (mmc) {
        me = mm_find(r, words, keep, &mh);
        if (ecen) { const unsigned t1 = pm_ticks(); mm_tk[0] += t1 - T0; mm_tc[0]++; T0 = t1; }
        if (me && mh && !(pm_drec_now() || (mm_hits & 63u) == 0u)) { /* a hit: the copy; the census (drec frames and 1 hit in 64) runs the full path and compares */
            mm_fast(me, p, r, keep); mm_models++; mm_hits++; me->blk = p; me->ctx = (uint8_t)rec_ctx; me->cg = mm_cg[rec_ctx];
            if (ecen) { mm_tk[1] += pm_ticks() - T0; mm_tc[1]++; }
            NDT_E(tq, NDT_RMDL); return;
        }
        if (me) memcpy(&mm_b, &nd_ds, sizeof mm_b);
    } else mm_skip++;
    unsigned U0 = ecen ? pm_ticks() : 0u, U1 = 0u;
    memcpy(p + 2, rec, G_PM_REC_WORDS * 8u); uint32_t* q = p + 2; uint32_t* o = q + 2 * G_PM_REC_WORDS;
    for (unsigned k = G_PM_REC_WORDS; k < words; k++) if (!IS_NOP(r[2 * k])) { o[0] = r[2 * k]; o[1] = r[2 * k + 1]; o += 2; }
    q[26] = keep; p[0] = NDC_HDR(NDC_MODEL, G_PM_REC_WORDS + keep, 0);
    cg_draw = 0u; /* DRAWFIX */
    { uint32_t* j = p + 2u + 2u * (G_PM_REC_WORDS + keep); j[0] = NDC_HDR(NDC_JUMP, 0, 0); j[1] = (uint32_t)(uintptr_t)(j + 2u + 2u * ND_MSNAP_U); } /* NREC1B */
    nd_msnap_pre(&nd_ds); /* NAT2C: the state before the record */
    if (ecen) { U1 = pm_ticks(); mm_tp[0] += U1 - U0; U0 = U1; }
    { const unsigned i = (q[0] >> 16) & 0xffu; nd_ds_model(&nd_ds, q, i < ND_RM_N ? nd_rm_tab[i] : NULL, i < ND_RM_N ? nd_rm_n[i] : 0u, nd_ds_unit); } /* NST2b: the model record feeds the core 1 state */ q[27] = cg_draw; /* DRAWFIX: R13 w1 */ if (ecen) { U1 = pm_ticks(); mm_tp[1] += U1 - U0; U0 = U1; } nd_msnap_rec(p, G_PM_REC_WORDS + keep); /* NREC1A: the model snap before the post range */ if (q[23]) nd_ds_range(&nd_ds, (const uint32_t*)(uintptr_t)q[23], NULL); /* NREC1A: custom gfx post, moved from nd_ds_model */
    p[1] = nd_mkey_a(q); /* HC6 step 2: key A of the model cache (the record part), hashed here on core 1 */
    if (ecen) { U1 = pm_ticks(); mm_tp[2] += U1 - U0; U0 = U1; }
    if (me) mm_done(me, r, keep, p, mh); /* DO1 */
    if (ecen) { mm_tp[3] += pm_ticks() - U0; }
    if (ecen) { const unsigned k = me ? 2u : 3u; mm_tk[k] += pm_ticks() - T0; mm_tc[k]++; mm_tm[k] += words; }
    NDT_E(tq, NDT_RMDL);
}
void nd_snap_mesh(void); /* NDR4: strong in nd_snap.c */
void nd_rec_spr(const void* rec, const void* geo) {
    NDT_B(tq); /* PROF2 */
    nd_snap_mesh(); /* NDR4: the snap of the sprite draw */
    rec_open();
    uint32_t* p = rec_take(2u + 2u * (G_PM_SPR_WORDS + 2u));
    ndc_n[NDC_SPR]++;
    p[0] = NDC_HDR(NDC_SPR, G_PM_SPR_WORDS + 2u, 0);
    p[1] = 0;
    memcpy(p + 2, rec, G_PM_SPR_WORDS * 8u);
    memcpy(p + 2 + 2 * G_PM_SPR_WORDS, geo, 16u);
    NDT_E(tq, NDT_RSPR);
}
/* D3: the draw record of a static list (gbi_custom.h gPmEntDrawRecord) and the G_DL of that list. form: record word 2 w0 (1: the animator form, log). */
static const NdDs* alt_s; /* NAT6E2: forward (tentative) definition, the initializer is below */
static int ent_has_call(const NdNDev* nt) { if (!nt) return 1; for (unsigned i = 0; i < nt->nu; i++) if ((nt->u[2u * i] >> 24) == ND_FS_CALL) return 1; return 0; } /* NAT6E2: no device entry counts as a call */
static uint32_t* ent_m1(const NdDs* s0, const NdNDev* nt, const void* list) { /* NAT6E2: the mode 1 copy (calls nested) of an entity list, from the state before the record */
    static NdDs es; es = *s0; const NdDs* const sa = alt_s; const unsigned char sr = nd_alt_raw_on, sl = nd_lsc_on; uint32_t ab[2];
    nd_lsc_on = 0; uint32_t* const br = nd_alt_open(); alt_s = &es; nd_alt_raw_on = 1;
    if (nt) nd_ds_pairs0(&es, nt->u, nt->nu); else nd_ds_list(&es, list, 0);
    nd_alt_close(br, ab); nd_altw[1] += nd_wdiff(ab[0], ab[1]); nd_alt_raw_on = sr; alt_s = sa; nd_lsc_on = sl; return br; }
void nd_rec_ent_draw(const void* list, unsigned segid, unsigned varray, unsigned form) {
    NDT_B(tq); /* PROF2 */
    nd_rec_ew(&nd_ds); /* NC0B */
    NdW2 r[G_PM_ENT_WORDS + 1];
    gPmEntDrawRecord(r, list, segid, varray);
    r[2].words.w0 = form;
    r[G_PM_ENT_WORDS].words.w0 = ND_OP_CALL_W0; /* HC4d2: the list call as a typed op (W6) */
    r[G_PM_ENT_WORDS].words.w1 = (uint32_t)(uintptr_t)list;
    rec_open();
    uint32_t* p = rec_take(2u + 2u * (G_PM_ENT_WORDS + 2u));
    ndc_n[NDC_ENT]++;
    p[0] = NDC_HDR(NDC_ENT, G_PM_ENT_WORDS + 2u, 0);
    p[1] = 0;
    memcpy(p + 2, r, sizeof r);
    const NdNDev* const ent_nt = nd_ntab_find(list); const int ent_c = ent_has_call(ent_nt); static NdDs ent_s0; if (ent_c) ent_s0 = nd_ds; /* NAT6E2: the state before the flat copy */
    uint32_t* const x = p + 2u + 2u * (G_PM_ENT_WORDS + 1u); uint32_t ab[2]; x[0] = x[1] = 0u; uint32_t* const br = nd_alt_open(); nd_alt_raw_on = 2; nd_alt_et_begin(); /* NAT5A */
    nd_lsc_begin(); nd_ds_list(&nd_ds, list, 0);
    nd_alt_raw_on = 0; nd_alt_close(br, ab); nd_altw[1] += nd_wdiff(ab[0], ab[1]); x[1] = (uint32_t)(uintptr_t)nd_alt_et_end(ab[1]); /* NAT5A */
    x[0] = (uint32_t)(uintptr_t)(ent_c ? ent_m1(&ent_s0, ent_nt, list) : br); /* NAT6E2: the copy for the G_DL of a refused record */
    NDT_E(tq, NDT_RENT);
    nd_lsc_end_at(p + 1); /* NST2C: the entity's list state on core 1 (core 0 runs it at nd_eg_run or walk_call) NREC2: the list snap table in header word 1 */
}
void nd_rec_ent(const void* rec) {
    nd_rec_ew(&nd_ds); /* NC0B */
    rec_open();
    uint32_t* p = rec_take(2u + 2u * G_PM_ENT_WORDS);
    ndc_n[NDC_ENT]++;
    p[0] = NDC_HDR(NDC_ENT, G_PM_ENT_WORDS, 0);
    p[1] = 0;
    memcpy(p + 2, rec, G_PM_ENT_WORDS * 8u);
}
void nd_snap_mesh(void); /* NDR0E2: prototype (fix: implicit declaration warning); strong in nd_snap.c */
void nd_snap_rect(void); /* NDR1C: strong in nd_snap.c */
int nd_anchor_mark; /* INTERP3: 1 while a HUD anchor is open (core 1, hud_element.c); the texrect records of it carry p[1] = 1 */
unsigned nd_scroll_cur; /* INTERP10: the scroll slot (pm_scroll_rec) of the rectangle being recorded; 0 none */
/* INTERP10: the scroll shift of a slot in the t = 0.5 pass (pm_interp.c). The default is the no-scroll answer for a unit without pm_interp.c. */
__attribute__((weak)) int pm_scroll_shift(unsigned slot, int* ds, int* dt) { (void)slot; *ds = *dt = 0; return 0; }
void nd_rec_texrect(uint32_t w0, uint32_t w1, uint32_t hs, uint32_t hd) {
    NDT_B(tq); /* PROF2 */
    nd_snap_rect(); /* NDR1C: the snap of every texture rectangle (memo: one per new input) */
    rec_open();
    uint32_t* p = rec_take(6);
    ndc_n[NDC_TEXRECT]++;
    p[0] = NDC_HDR(NDC_TEXRECT, 2, 0);
    p[1] = (uint32_t)nd_anchor_mark | (nd_scroll_cur << 8); /* INTERP3; INTERP10: bits 8.. the scroll slot; INTERP12: also without an anchor */
    p[2] = w0;
    p[3] = w1;
    p[4] = hs;
    p[5] = hd;
    NDT_E(tq, NDT_RSPR);
}
/* GD9A: the bracket flag and the weak no-ops (nd_ublk.c, strong) for the units that link nd_rec.c alone */
int nd_ub_on;
/* GD9A2: nd_ds size and address for nd_ublk.c (its citro3d include clashes with nd_ds.h, which includes nd_int.h) */
unsigned nd_ds_size(void) { return (unsigned)sizeof(NdDs); }
const void* nd_ds_addr(void) { return &nd_ds; }
__attribute__((weak)) void nd_ublk_unit(uint32_t w0, uint32_t w1) { (void)w0; (void)w1; }
__attribute__((weak)) void nd_ublk_napi(NdNapiRun run, const void* rec, unsigned units) { (void)run; (void)rec; (void)units; }
/* NATIVEAPI: a native draw record (nd_api.h). units 1 to 255. */
static __attribute__((cold, noinline)) void napi_bad(unsigned units) {
    pm_log_e("ndc: native draw record of %u units (1 to 255)", units);
    pm_fatal_stop("ndc: bad native draw record");
}
static uint32_t* napi_last; /* NCONV1D1: the data of the last nd_rec_napi record (nd_rec_last_pay) */
void nd_rec_napi(NdNapiRun run, const void* rec, unsigned units) { if (__builtin_expect(nd_ub_on, 0)) nd_ublk_napi(run, rec, units); /* GD9A */
    if (units == 0u || units > 255u) napi_bad(units);
    rec_open();
    uint32_t* p = rec_take(2u + 2u * units);
    ndc_n[NDC_NAPI]++;
    p[0] = NDC_HDR(NDC_NAPI, units, 0);
    p[1] = (uint32_t)(uintptr_t)run;
    memcpy(p + 2, rec, units * 8u);
    napi_last = p + 2u;
}
static unsigned ndc_snapc; /* NDR3: the records of nd_rec_napi_s (not a command of the snap memo) */
void nd_rec_napi_s(NdNapiRun run, const void* rec, unsigned units) { if (__builtin_expect(nd_ub_on, 0)) nd_ublk_napi(run, rec, units); /* GD9A */ /* NDR3: as nd_rec_napi; the runner takes the armed snap */
    if (units == 0u || units > 255u) napi_bad(units);
    rec_open();
    uint32_t* p = rec_take(2u + 2u * units);
    ndc_n[NDC_NAPI]++;
    ndc_snapc++;
    p[0] = NDC_HDR(NDC_NAPI, units, 1);
    p[1] = (uint32_t)(uintptr_t)run;
    memcpy(p + 2, rec, units * 8u);
    napi_last = p + 2u; /* NAT5R */
}
/* NDR5: a transform record is taken as a state op: the shadow stays, no dschk record, nd_ds.sc_lost stays (rec_take :188-201) */
void nd_rec_xf(NdNapiRun run, const uint32_t* rec) {
    st_take = 1;
    nd_rec_napi(run, rec, 1u);
    st_take = 0;
}
/* NDR0E2: a snap record taken as a state op (shadow, dschk and sc_lost stay) */
void nd_rec_st(NdNapiRun run, const void* rec, unsigned units) {
    st_take = 1;
    nd_rec_napi(run, rec, units);
    st_take = 0;
}
/* NATIVEAPI S4: a run of particle draws (nd_api.h NdParts). S7CONV: a list is a flat particle list when its v2 entry has
 * NDN_FL_PARTS (nd_gtab.h: the build-time form of the old parts_ok rule, proven equal by nd_gtab_test.c). Memo: the last 8 lists found. */
/* NST2C: the units of a native record feed core 1 (nd_ds_unit; a sync is skipped) */
void nd_ds_feed(const uint32_t* u, unsigned n) {
    for (unsigned k = 0; k < n; k++) if (u[2u * k] != ND_NOP_A) nd_ds_unit(&nd_ds, u[2u * k], u[2u * k + 1u]);
}
void nd_rec_nr(uint32_t w0, uint32_t w1); /* the stream form of one typed unit (below) */
static const NdNDev* parts_tab(const void* l) {
    static const void* memo_l[8];
    static const NdNDev* memo_t[8];
    static unsigned mi;
    for (unsigned k = 0; k < 8u; k++) if (memo_l[k] == l) return memo_t[k];
    const NdNDev* t = nd_ntab_find(l);
    if (!t || !(t->fl & NDN_FL_PARTS)) return NULL;
    memo_l[mi] = l; memo_t[mi] = t; mi = (mi + 1u) & 7u;
    return t;
}
void nd_parts_begin(NdParts* b, unsigned pre, unsigned post) {
    b->n = 0; b->pre = pre; b->m = pre + 1u + post; b->ok = 0; b->list = NULL;
}
/* units: m units (8 bytes each) of one instance; the ND_FS_CALL unit of its list at index pre (the push form). A list that is not a particle list
 * (or a call that is not the push form) takes the stream form of its units: the open run is recorded first, so the order is kept. */
void nd_parts_add(NdParts* b, const uint32_t* units) {
    const unsigned m = b->m, pre = b->pre;
    const uint32_t a = units[2u * pre + 1u];
    const NdNDev* t = units[2u * pre] == ND_OP_CALL_W0 && is_host(a) ? parts_tab((const void*)(uintptr_t)a) : NULL;
    if (!t) {
        nd_parts_end(b);
        for (unsigned k = 0; k < m; k++) nd_rec_nr(units[2u * k], units[2u * k + 1u]);
        return;
    }
    memcpy(b->u + 2u + 2u * m * b->n, units, 2u * m * 4u);
    b->u[2u + 2u * m * b->n + 2u * pre + 1u] = (uint32_t)(uintptr_t)t; /* DEL5B2: the call unit carries the v2 entry (nd_parts_run, nd_part_draw) */
    b->n++;
    /* the record: 1 + n * m units (at most 255); the instances sit in u (252 units) */
    if (1u + (b->n + 1u) * m > 255u || (b->n + 1u) * m > 252u) nd_parts_end(b);
}
void nd_parts_end(NdParts* b) {
    if (!b->n) return;
    const unsigned n = b->n, pre = b->pre, m = b->m; static const uint32_t z[2] = { 0u, 0u };
    nd_rec_napi(nd_pbeg_run, z, 1u); nd_ds.sc_lost = 1; nd_snap_vprim(1u); /* NAT5E: the run start (a command, as the old record): vprim 1, sc_ok 0 */
    for (unsigned k = 0; k < n; k++) { const uint32_t* p = b->u + 2u + 2u * m * k;
        for (unsigned j = 0; j < m; j++) { if (j == pre) { nd_snap_mesh(); nd_rec_nat(nd_pdraw_run, p[2u * j + 1u], 0u); } /* NAT5E: the instance snap and the list draw */
            else if (p[2u * j] != ND_NOP_A) nd_rec_nr(p[2u * j], p[2u * j + 1u]); } }
    nd_rec_nat(nd_pend_run, 0u, 0u); nd_snap_vprim(0u); nd_ds.sc_lost = 0; nd_ds.sc_dirty = 0; /* NAT5E: the run end (nd_comb_sync on core 0) */
    b->n = 0;
}
void nd_ds_feed_dir(const uint32_t* u, unsigned n) { nd_ds_feed(u, n); nd_ds.sc_lost = 1; } /* NST2J: a direct draw ends with sc_ok 0 */
static void xr_put(NdNapiRun run, uint32_t w0, uint32_t w1, unsigned need) { /* NAT5G: into the open record of run, else a new one (flag 1 keeps the snap arm) */
    uint32_t* h = st_hdr; st_take = 1; if (h && h[1] == (uint32_t)(uintptr_t)run && wp == st_end && ((h[0] >> 16) & 0xffu) + need <= 255u && wp + 2u * need <= wend) {
        h[0] += 1u << 16; uint32_t* p = rec_take(2); st_take = 0; p[0] = w0; p[1] = w1; st_hdr = h; st_end = wp; return; }
    uint32_t* p = rec_take(2u + 2u * need); wp = p + 4; st_take = 0; ndc_n[NDC_NRUN]++; /* room for need units in this chunk */
    p[0] = NDC_HDR(NDC_NAPI, 1u, 1u); p[1] = (uint32_t)(uintptr_t)run; p[2] = w0; p[3] = w1; st_hdr = p; st_end = wp; }
unsigned nd_left_units; static __attribute__((cold, noinline)) void left_unit(uint32_t w0) { static unsigned n; nd_left_units++; if (n++ < 4u) pm_log_e("ndc: unit %08x has no record (not run)", (unsigned)w0); } /* NAT6F */
static NdNapiRun cp_run(uint32_t w0, uint32_t w1) { switch (w0 >> 24) { case ND_FS_VTX: return nd_vtx_run; case ND_FS_TRI1: return nd_tri1_run; case ND_FS_TRI2: return nd_tri2_run; case ND_FS_MTX: return nd_mtx_run; case ND_FS_POPMTX: return nd_pop_run; case ND_FS_MOVEMEM: return nd_mvm_run; /* NAT6G1, core 1: the runner of a unit, NULL: none */
    case ND_FS_CALL: return nd_call_run; case ND_FS_TXR: return nd_txr_run; case ND_FS_RECT: return (w1 & ND_FS_RECT_TEX) ? nd_rtex_run : nd_frect_run;
    case ND_FS_MISC: switch ((w0 & 0xffffffu) >> 16) { case ND_FS_MISC_NOP: return nd_nop_run; case ND_FS_MISC_LST: return nd_lst_run; case ND_FS_MISC_ND: return nd_mnd_run; case ND_FS_MISC_MODVTX: return nd_mvx_run; case ND_FS_MISC_CIMG: return nd_cimg_run; default: return NULL; } default: return NULL; } }
static unsigned char cp_half; /* NAT6G1: the half units still owed to a texture rectangle record */
static void cp_put(const NdDs* s, uint32_t w0, uint32_t w1) { if (w0 == ND_NOP_A && cp_half) { cp_half--; xr_put(nd_rtex_run, w0, w1, 1u); return; } /* NAT6G1 */
    if ((w0 >> 24) == ND_FS_VTX) { xr_put(nd_vtx_run, w0, w1, 2u); xr_put(nd_vtx_run, s->w.geom, (s->w.tex_ss << 16) | (s->w.tex_ts & 0xffffu), 1u); return; } /* NC0B: the vertex load carries its geom and tss */
    const NdNapiRun r = cp_run(w0, w1); if (!r) { left_unit(w0); return; } cp_half = r == nd_rtex_run ? 2u : 0u; xr_put(r, w0, w1, r == nd_rtex_run ? 3u : 1u); } /* NAT6F fallback for END, DROP, untyped, MISC_EP */
/* HC4d2: a typed op into the open state run (the shadow decides a drop). */
static void rec_op_t(const uint32_t t[2]) {
    rec_open();
    ndc_sw++;
    if (sh_drop(t)) return; /* HC4b: a typed op the shadow drops is not written */
    cp_put(&nd_ds, t[0], t[1]);
}
static __attribute__((cold, noinline)) void word_bad(uint32_t w0) {
    static int k;
    if (k++ < 4) pm_log_e("ndc: untyped word %08x not recorded", (unsigned)w0);
}
#define ND_WK(f) __attribute__((weak)) void f(const uint32_t* r) { (void)r; } /* NAT6G1: strong in nd_walk.c */
ND_WK(nd_vtx_run)
ND_WK(nd_ew_run)
ND_WK(nd_tri1_run)
ND_WK(nd_tri2_run)
ND_WK(nd_mtx_run)
ND_WK(nd_pop_run)
ND_WK(nd_mvm_run)
ND_WK(nd_call_run)
ND_WK(nd_txr_run)
ND_WK(nd_frect_run)
ND_WK(nd_lst_run)
ND_WK(nd_mnd_run)
ND_WK(nd_mvx_run)
ND_WK(nd_cimg_run)
ND_WK(nd_nop_run)
ND_WK(nd_rtex_run) /* NAT6G1 */
__attribute__((weak)) void nd_cpy_run(const uint32_t* r) { (void)r; } /* NAT6B: strong in nd_walk.c */
/* HC4a: typed on the recorder (nd_op.h). HC4e4: an untyped word is not recorded. */
__attribute__((weak)) void nd_sci_run(const uint32_t* r) { (void)r; } __attribute__((weak)) void nd_geo_run(const uint32_t* r) { (void)r; } __attribute__((weak)) void nd_mw_run(const uint32_t* r) { (void)r; } /* NAT4I: strong in nd_set.c */
__attribute__((weak)) void nd_tex_run(const uint32_t* r) { (void)r; } __attribute__((weak)) void nd_omh_run(const uint32_t* r) { (void)r; } /* NAT4J: strong in nd_set.c */
static void rec_nat(NdNapiRun run, uint32_t a, uint32_t b) { /* NAT4I: a native state record in the place of a stream unit; header flag 1 keeps the snap arm */
    st_take = 1; uint32_t* p = rec_take(4); st_take = 0; ndc_n[NDC_NRUN]++;
    p[0] = NDC_HDR(NDC_NAPI, 1, 1); p[1] = (uint32_t)(uintptr_t)run; p[2] = a; p[3] = b; }
void nd_rec_nat(NdNapiRun run, uint32_t a, uint32_t b) { rec_open(); rec_nat(run, a, b); } /* NAT5E */
static unsigned char cg_keep;
void nd_rec_cgfx(int on) { nd_uq_sync(); /* L1Q1 */ cg_keep = (unsigned char)(on != 0); cg_pre = on == 1 ? wp : NULL; } /* NAT6A: a custom gfx range keeps its combine class units (nd_r11_walk). 1: pre range, 2: post range */
__attribute__((weak)) void nd_txs_run(const uint32_t* r) { (void)r; } __attribute__((weak)) void nd_oml_run(const uint32_t* r) { (void)r; } __attribute__((weak)) void nd_prim_run(const uint32_t* r) { (void)r; } /* NAT6A: strong in nd_walk.c */
__attribute__((weak)) void nd_epm_run(const uint32_t* r) { (void)r; } __attribute__((weak)) void nd_cbd_run(const uint32_t* r) { (void)r; } /* NAT6C: strong in nd_walk.c */
void nd_cgv_run(const uint32_t* r) { (void)r; } /* RUINS2: the value of a marked unit of a custom gfx range, data for nd_r11_walk only */
static const NdDs* alt_s = &nd_ds; /* NAT5T: the state that the txr puts read (a scratch copy on the static paths) */
static uint32_t txr_take(uint32_t a, uint32_t b) { /* NAT5T, core 1: the window of a TILESIZE of tile 0 or 1, as nd_tsz_set and tex_tile1 compute it */
    const NdDs* s = alt_s; const NdTst* t = &s->w.tst1; const unsigned tile = (b >> 24) & 7u; NdWin wn;
    int uls = (int)((a >> 12) & 0xfff), ult = (int)(a & 0xfff), lrs = (int)((b >> 12) & 0xfff), lrt = (int)(b & 0xfff);
    if (((lrs - uls) >> 2) + 1 <= 0 || ((lrt - ult) >> 2) + 1 <= 0) tex_win_s25(&uls, &ult, &lrs, &lrt, t->tile_wrap[tile][0], t->tile_wrap[tile][2], t->tile_wrap[tile][1], t->tile_wrap[tile][3]);
    NdTxR* r = (NdTxR*)nd_rec_data_st(sizeof *r); memset(r, 0, sizeof *r);
    if (tile == 0u) nd_texw0(t, &s->tm, s->w.timg, uls, ult, lrs, lrt, &wn); else nd_texw1(t, &s->tm, s->w.timg, uls, ult, lrs, lrt, &wn);
    r->tile = tile; r->uls = uls; r->ult = ult; r->lrs = lrs; r->lrt = lrt; r->src = wn.src; r->w = wn.w; r->h = wn.h; r->stride = wn.stride; r->x0 = wn.x0;
    r->pal = s->tm.tlut_pal[t->tile_pal[tile] & 15] ? s->tm.tlut_pal[t->tile_pal[tile] & 15] : s->w.tlut; r->pal_n = s->w.tlut_n; r->timg = s->w.timg;
    r->cw0 = s->w.comb_w0; r->cw1 = s->w.comb_w1; r->prim = s->w.prim; r->env = s->w.envc; /* SHADE: core 0 applies its snap at a draw, so tex_shaded0 cannot read them there */
    if (tile == 1u && t->tile_fmt[1] == 2 && t->tile_siz[1] == 0 && s->tm.ld_valid && s->w.timg) { r->m1v = 1; r->m1src = (const uint8_t*)s->w.timg + (size_t)s->tm.ld_y * (size_t)t->timg_stride + (size_t)s->tm.ld_x;
        r->m1stride = t->timg_stride * 2; r->m1w = ((lrs - uls) >> 2) + 1; r->m1h = ((lrt - ult) >> 2) + 1; r->m1x0 = uls >> 2; r->m1y0 = ult >> 2; } /* tex_tile1 :457-466 */
    return (uint32_t)(uintptr_t)r; }
static void rec_nat2(NdNapiRun run, uint32_t a, uint32_t b, uint32_t c, uint32_t d) { st_take = 1; uint32_t* p = rec_take(6); st_take = 0; ndc_n[NDC_NRUN]++; p[0] = NDC_HDR(NDC_NAPI, 2, 1); p[1] = (uint32_t)(uintptr_t)run; p[2] = a; p[3] = b; p[4] = c; p[5] = d; } /* NSET1: 2 units, flag 1 keeps the snap arm */
static void rec_ew(const NdDs* s) { NdSnapBind t[2]; nd_snap_bind(&s->w.td[0], &s->w.tst1, 0, &t[0]); nd_snap_bind(&s->w.td[1], &s->w.tst1, 1, &t[1]);
    if (!ew_lb || memcmp(t, ew_lv, sizeof t)) { NdSnapBind* const d = (NdSnapBind*)nd_rec_data_st(sizeof t); memcpy(d, t, sizeof t); memcpy(ew_lv, t, sizeof t); ew_lb = d; }
    if (!ew_sb || memcmp(s->w.segbase, ew_sv, 64u)) { uint32_t* const d = (uint32_t*)nd_rec_data_st(64u); memcpy(d, s->w.segbase, 64u); memcpy(ew_sv, s->w.segbase, 64u); ew_sb = d; } /* NC0F */
    st_take = 1; uint32_t* p = rec_take(10); st_take = 0; ndc_n[NDC_NRUN]++; p[0] = NDC_HDR(NDC_NAPI, 4, 1); p[1] = (uint32_t)(uintptr_t)nd_ew_run; p[2] = s->w.geom; p[3] = (s->w.tex_ss << 16) | (s->w.tex_ts & 0xffffu); p[4] = s->w.omode_l; p[5] = s->w.omode_h; p[6] = (uint32_t)(uintptr_t)ew_lb; p[7] = ND_FOGPK(s->fog_fm, s->fog_fo); p[8] = (uint32_t)s->w.tex_on; p[9] = (uint32_t)(uintptr_t)ew_sb; } /* NC0F: word 7 = the segment block; NC0B: the entry record of a static call, as rec_nat2 (4 units, flag 1); NC0C: word 4 = the tile block pointer; NC0V: words 5 and 6 = fog and tex_on */
void nd_rec_ew(const NdDs* s) { rec_open(); rec_ew(s); }
NdDs* nd_alt_scr_on(void) { static NdDs scr; scr = nd_ds; alt_s = &scr; return &scr; } /* NAT5T: a scratch copy of core 1 state for the static paths (nd_rec_ndev, the stream CALL, nd_rec_alt_raw): core 1 state stays as it was */
void nd_alt_scr_off(void) { alt_s = &nd_ds; } /* NAT5T */
static void rec_nr0(uint32_t w0, uint32_t w1) { if (__builtin_expect(nd_ub_on, 0)) nd_ublk_unit(w0, w1); /* GD9A; L1Q1: the body of nd_rec_nr */
    const uint32_t t[2] = { w0, w1 };
    const int tq = pm_ph_on && !rnr_d; if (__builtin_expect(tq, 0)) pm_gpu_ndt_push(); uq_run += !rnr_d; rnr_d++; nd_rnr_n++; /* PROF2; L1PH0 */
    if (__builtin_expect(!nd_op_typed(w0 >> 24), 0)) { word_bad(w0); { rnr_d--; if (__builtin_expect(tq, 0)) pm_gpu_ndt_pop(NDT_RNR); return; } }
    if ((w0 >> 24) == ND_FS_TRI1 || (w0 >> 24) == ND_FS_TRI2) nd_snap_mesh(); /* NAT2G: every stream triangle has a snap, or the memo says the last one holds */
    if ((w0 >> 24) == ND_FS_RECT && !(w1 & ND_FS_RECT_TEX)) nd_snap_rect(); /* NAT2H: a fill rectangle takes a snap, as a texture rectangle (nd_rec_texrect :264) */
    const unsigned id = w0 >> 24; const int lost = nd_ds.sc_lost, dirty = nd_ds.sc_dirty; /* NAT4A */
    const unsigned ch = nd_ds_apply(&nd_ds, w0, w1); /* NAT4A: nd_ds_unit's work, with the change bit */
    rec_open(); ndc_sw++; if (sh_drop(t)) { rnr_d--; if (__builtin_expect(tq, 0)) pm_gpu_ndt_pop(NDT_RNR); return; } /* NAT4A: rec_op_t, inline */
    if (id == ND_FS_SCISSOR || id == ND_FS_GEOM || id == ND_FS_MW || id == ND_FS_TEXTURE || id == ND_FS_OMH) { const uint32_t mk = nd_ds_ep_rule(w0, ch, lost, dirty) ? 0x80000000u : 0u; /* NAT4I: no mark, no unit */
        if (id == ND_FS_SCISSOR) rec_nat(nd_sci_run, ((uint32_t)nd_ds.sci_x0 & 0xffffu) | (uint32_t)nd_ds.sci_y0 << 16, ((uint32_t)nd_ds.sci_x1 & 0xffffu) | (uint32_t)nd_ds.sci_y1 << 16);
        else if (id == ND_FS_GEOM) rec_nat(nd_geo_run, nd_ds.w.geom, mk);
        else if (id == ND_FS_TEXTURE) rec_nat(nd_tex_run, (w0 & 0xffffffu) | mk, w1); /* NAT4J */
        else if (id == ND_FS_OMH) rec_nat(nd_omh_run, (w0 & 0xffffu) | mk | (nd_sv_sync(w0) ? 0x40000000u : 0u), w1); /* NAT4J; NSET1: bit 30 is the cycle sync */
        else { const unsigned k = (w0 >> 16) & 0xffu, g = w0 & 0xffffu; rec_nat(nd_mw_run, (w0 & 0xffffffu) | mk, (k == ND_FS_MW_SEG && g < 16u) ? nd_ds.w.segbase[g] : k == ND_FS_MW_NUMLIGHT ? nd_ds.lt_n : w1); }
        { rnr_d--; if (__builtin_expect(tq, 0)) pm_gpu_ndt_pop(NDT_RNR); return; } }
    if ((id >= ND_FS_OMH && id <= ND_FS_COMB) || (id >= ND_FS_TIMG && id <= ND_FS_LOADTLUT)) { /* NAT4G */ const unsigned rc = nd_ds_ep_rule(w0, ch, lost, dirty);
        if (id >= ND_FS_TIMG && !(id == ND_FS_TILESIZE && ((w1 >> 24) & 7u) < 2u)) { uint32_t v[2]; const NdNapiRun f = nd_sv_enc(&nd_ds, w0, w1, v); rec_nat2(nd_txs_run, w0, (uint32_t)(uintptr_t)f, v[0], v[1]); { rnr_d--; if (__builtin_expect(tq, 0)) pm_gpu_ndt_pop(NDT_RNR); return; } } /* NSET1 */ /* NAT6A: a texture unit and its mark (rc is never 0 here) */
        if (!rc && (id == ND_FS_OML || (id >= ND_FS_PRIM && id <= ND_FS_PRIMZ) || id == ND_FS_RARE || id == ND_FS_COMB)) { if (id == ND_FS_OML) rec_nat(nd_oml_run, w0 & 0xffffffu, w1); else if (id == ND_FS_PRIM) rec_nat(nd_prim_run, w0 & 0xffffffu, w1); else if (cg_keep) rec_nat(nd_cbd_run, w0, w1); { rnr_d--; if (__builtin_expect(tq, 0)) pm_gpu_ndt_pop(NDT_RNR); return; } } /* NAT6A; NAT6C: a custom gfx range keeps the others as data records */
        if (rc && cg_keep && (id == ND_FS_OML || (id >= ND_FS_PRIM && id <= ND_FS_PRIMZ) || id == ND_FS_RARE || id == ND_FS_COMB)) rec_nat(nd_cgv_run, w0, w1); /* RUINS2 */
        if (rc) { rec_nat(nd_epm_run, 0u, rc | (lost ? 0x100u : 0u) | (dirty ? 0x200u : 0u) | (ch & 1u) << 10); /* NAT4B: the cut and its reason; NAT6C: a native record */
            if (id == ND_FS_OML || (id >= ND_FS_PRIM && id <= ND_FS_PRIMZ) || id == ND_FS_RARE || id == ND_FS_COMB) { rnr_d--; if (__builtin_expect(tq, 0)) pm_gpu_ndt_pop(NDT_RNR); return; } } } /* NAT4K: a marked combine class unit is not recorded */
    if (id == ND_FS_CALL) { /* NAT5T: the called static list as a raw alt range, its tile sizes carry the core 1 window; core 1 state keeps no nested state */
        NdDs* const sc = nd_alt_scr_on(); const unsigned char om = nd_alt_raw_on; nd_alt_raw_on = 1; uint32_t* const blk = nd_alt_call(w0, w1);
        nd_ds_list(sc, (const void*)(uintptr_t)w1, 1); nd_ds.w.tex_on = sc->w.tex_on; nd_ds.fog_fm = sc->fog_fm; nd_ds.fog_fo = sc->fog_fo; /* NC0V: these 3 fields leak out of a called list, as core 0 nd_c0 did */ nd_alt_call_end(blk); nd_altw[2] += nd_wdiff(blk[1], blk[2]); nd_alt_raw_on = om; nd_alt_scr_off(); { rnr_d--; if (__builtin_expect(tq, 0)) pm_gpu_ndt_pop(NDT_RNR); return; } }
    if (id == ND_FS_TILESIZE && ((w1 >> 24) & 7u) < 2u) { cp_put(&nd_ds, ND_FS_W0(ND_FS_TXR, 0), txr_take(w0, w1)); { rnr_d--; if (__builtin_expect(tq, 0)) pm_gpu_ndt_pop(NDT_RNR); return; } } /* NAT5T */
    cp_put(&nd_ds, t[0], t[1]); /* NAT4A */
    rnr_d--; if (__builtin_expect(tq, 0)) pm_gpu_ndt_pop(NDT_RNR);
}
void nd_rec_nr(uint32_t w0, uint32_t w1) { nd_uq_sync(); rec_nr0(w0, w1); } /* L1Q1: the immediate form (recorder loops, buffered sites) */
/* NAT5R, core 1: a record (run, rec, units) with one spare unit, then its fallback units au as an alt range that the main stream jumps over.
 * The spare unit holds the range bounds (nd_alt_run). The units feed nd_ds (nd_rec_nr); the snap memo restarts at both ends. */
unsigned nd_altu_n, nd_altr_n; /* NAT8A */ /* core 1 nd_alt_put and nd_rec_alt calls */
void nd_rec_alt(NdNapiRun run, const void* rec, unsigned units, int s, const uint32_t* au, unsigned an, int lost) { if (__builtin_expect(nd_ub_on, 0)) nd_ublk_napi(run, rec, units); /* GD9A */
    nd_altr_n++; NDT_B(nt8); /* NAT8A */
    if (units + 1u > 255u) napi_bad(units + 1u); /* NAT5R */
    rec_open(); uint32_t* p = rec_take(4u + 2u * units); ndc_n[NDC_NAPI]++; if (s) ndc_snapc++; /* NAT5R */
    p[0] = NDC_HDR(NDC_NAPI, units + 1u, s ? 1u : 0u); p[1] = (uint32_t)(uintptr_t)run; memcpy(p + 2, rec, units * 8u); napi_last = p + 2u; /* NAT5R */
    uint32_t* const ab = p + 2u + 2u * units; ab[0] = ab[1] = 0u;
    uint32_t* const br = rec_take(2); br[0] = NDC_HDR(NDC_JUMP, 0, 0); br[1] = 0u; ab[0] = (uint32_t)(uintptr_t)wp; nd_snap_task(); /* NAT5R */
    for (unsigned k = 0; k < an; k++) { const uint32_t w0 = au[2u * k], w1 = au[2u * k + 1u];
        if (w0 == ND_NOP_A) continue;
        if ((w0 >> 24) == ND_FS_RECT && (w1 & ND_FS_RECT_TEX) && k + 2u < an) { nd_rec_texrect(w0, w1 & ~ND_FS_RECT_TEX, au[2u * k + 3u], au[2u * k + 5u]); k += 2u; continue; } /* as nd_rec_list */
        nd_rec_nr(w0, w1); }
    st_hdr = NULL; sh_all(); nd_snap_task(); br[1] = (uint32_t)(uintptr_t)wp; ab[1] = (uint32_t)(uintptr_t)wp; /* NAT5R */ nd_altw[3] += nd_wdiff(ab[0], ab[1]); /* PERF0 */
    if (lost) nd_ds.sc_lost = 1; /* the old nd_ds_feed_dir */ NDT_E(nt8, NDT_ALT); /* NAT8A */
}
/* NAT5T, core 1: as nd_rec_alt, the fallback units au copied raw (tile sizes of tile 0 and 1 carry their window); the units apply to a scratch copy of core 1 state, which stays as it was. */
void nd_alt_put(uint32_t w0, uint32_t w1);
static void alt_call_raw(const NdDs* sc, uint32_t w0, uint32_t w1) { /* NAT6E1: a call unit of a raw fallback range as a nested raw copy (as nd_rec_nr), from a copy of sc */
    static NdDs cs; cs = *sc; const NdDs* const sa = alt_s; const unsigned char om = nd_alt_raw_on; alt_s = &cs; nd_alt_raw_on = 1;
    uint32_t* const blk = nd_alt_call(w0, w1); nd_ds_list(&cs, (const void*)(uintptr_t)w1, 1); nd_alt_call_end(blk);
    nd_alt_raw_on = om; alt_s = sa; }
void nd_rec_alt_raw(NdNapiRun run, const void* rec, unsigned units, int s, const uint32_t* au, unsigned an) {
    if (units + 1u > 255u) napi_bad(units + 1u);
    rec_open(); uint32_t* p = rec_take(4u + 2u * units); ndc_n[NDC_NAPI]++; if (s) ndc_snapc++;
    p[0] = NDC_HDR(NDC_NAPI, units + 1u, s ? 1u : 0u); p[1] = (uint32_t)(uintptr_t)run; memcpy(p + 2, rec, units * 8u); napi_last = p + 2u;
    uint32_t* const ab = p + 2u + 2u * units; ab[0] = ab[1] = 0u;
    uint32_t* const br = rec_take(2); br[0] = NDC_HDR(NDC_JUMP, 0, 0); br[1] = 0u; ab[0] = (uint32_t)(uintptr_t)wp; nd_snap_task();
    NdDs* const sc = nd_alt_scr_on();
    for (unsigned k = 0; k < an; k++) { const uint32_t w0 = au[2u * k], w1 = au[2u * k + 1u]; if ((w0 >> 24) == ND_FS_CALL) { alt_call_raw(sc, w0, w1); continue; } /* NAT6E1 */ const int lost = sc->sc_lost, dirty = sc->sc_dirty; nd_alt_put(w0, w1); nd_alt_mark(nd_ds_ep_rule(w0, nd_ds_apply(sc, w0, w1), lost, dirty)); } /* NAT6B */
    nd_alt_scr_off();
    st_hdr = NULL; sh_all(); nd_snap_task(); br[1] = (uint32_t)(uintptr_t)wp; ab[1] = (uint32_t)(uintptr_t)wp; nd_altw[3] += nd_wdiff(ab[0], ab[1]); /* PERF0 */
}
static uint32_t* c6_slot; static uint32_t c6_w0, c6_w1; static unsigned char c6_app; void nd_alt_mark(unsigned rc) { if (c6_slot) { { const unsigned id = c6_w0 >> 24; if (!rc && c6_app && wp == c6_slot + 4 && id != ND_FS_OMH && id != ND_FS_OML && id != ND_FS_PRIM && id != ND_FS_TEXTURE) { wp -= 4; st_hdr[0] -= 2u << 16; st_end = wp; nd_altw[7]++; c6_slot = NULL; return; } } /* ALTU: cp_unit applies no unmarked unit of this id (nd_walk.c:264-271) */ uint32_t v[2]; const NdNapiRun f = nd_sv_enc(alt_s, c6_w0, c6_w1, v); c6_slot[0] = (rc ? ND_C6_MARK : ND_NOP_A) | (c6_w0 >> 24) | (nd_sv_sync(c6_w0) ? ND_SV_SYNC : 0u); c6_slot[1] = (uint32_t)(uintptr_t)f; c6_slot[2] = v[0]; c6_slot[3] = v[1]; } c6_slot = NULL; } /* NAT6B: after the apply of the unit nd_alt_put wrote last */ /* NSET2: the slot gets the mark, the applier and the 2 values of the applied state */
/* NAT5F, core 1: a raw alt range. The units are copied as they are (no mark, no shadow drop, no snap); core 0 runs them with its list executor.
 * A texture rectangle and its 2 RDPHALF units stay in one nd_ctl_rec record (nr_ctl reads at[3], at[5]). */
static unsigned char alt_sd; /* NWS4A: a state unit came since the last copy snap */
void nd_alt_put(uint32_t w0, uint32_t w1) { nd_altu_n++; NDT_B(nt8); /* NAT8A */
    const unsigned id = w0 >> 24; c6_slot = NULL; /* NAT6B */ const int dr = id == ND_FS_TRI1 || id == ND_FS_TRI2 || id == ND_FS_RECT; if (!dr && id != ND_FS_VTX && id != ND_FS_MTX && id != ND_FS_POPMTX && w0 != ND_NOP_A) alt_sd = 1; /* NWS4A */
    if ((w0 >> 24) == ND_FS_TILESIZE && ((w1 >> 24) & 7u) < 2u) { w1 = txr_take(w0, w1); w0 = ND_FS_W0(ND_FS_TXR, 0); } /* NAT5T */
    else if ((id >= ND_FS_OMH && id <= ND_FS_COMB) || (id >= ND_FS_TIMG && id <= ND_FS_LOADTLUT)) { uint32_t* const h0 = st_hdr; xr_put(nd_cpy_run, ND_NOP_A | id, (uint32_t)(uintptr_t)nd_sv_nop, 2u); c6_slot = wp - 2; c6_w0 = w0; c6_w1 = w1; /* NSET2 */ xr_put(nd_cpy_run, w0, w1, 1u); c6_app = h0 != NULL && st_hdr == h0; /* ALTU: both units went into an open record */ NDT_E(nt8, NDT_ALT); return; } /* NAT6B: slot and unit in one record */
    if (dr && nd_alt_raw_on != 2u && (nd_lsc_on ? id == ND_FS_RECT : alt_sd)) { alt_sd = 0; nd_snap_alt(alt_s, id == ND_FS_RECT); } /* NWS4A; WIPE: the list snap table holds triangles only, so each rectangle of a drawing list takes its own snap */
    cp_put(alt_s, w0, w1); NDT_E(nt8, NDT_ALT); /* NAT8A */ } /* NAT5G: xr_put need 3 holds the NAT5F rectangle rule */
void nd_rec_shreset(void) { rec_open(); st_hdr = NULL; sh_all(); } /* MCOPY2: the stream shadow restarts at a model range unit */
uint32_t* nd_alt_open(void) { rec_open(); alt_sd = 1; /* NWS4A */ uint32_t* const br = rec_take(2); br[0] = NDC_HDR(NDC_JUMP, 0, 0); br[1] = 0u; st_hdr = NULL; sh_all(); return br; }
void nd_alt_close(uint32_t* br, uint32_t* ab) { rec_open(); st_hdr = NULL; sh_all(); br[1] = (uint32_t)(uintptr_t)wp; ab[0] = (uint32_t)(uintptr_t)(br + 2); ab[1] = (uint32_t)(uintptr_t)wp; }
/* NAT5N, core 1: a call unit inside a raw alt range. A block {list word, a, b} in stream data, the unit CALL | 2 with w1 = the block,
 * then a jump over the nested range that ds_pairs fills with the called list; nd_alt_call_end closes it (blk[3] keeps the jump). */
uint32_t* nd_alt_call(uint32_t w0, uint32_t w1) {
    nd_rec_ew(alt_s); /* NC0B */
    uint32_t* const blk = (uint32_t*)nd_rec_data_st(24u); blk[0] = w1; blk[1] = blk[2] = 0u; blk[4] = 0u; /* NAT5A */
    nd_alt_put(w0 | 2u, (uint32_t)(uintptr_t)blk); blk[3] = (uint32_t)(uintptr_t)nd_alt_open(); return blk; }
void nd_alt_call_end(uint32_t* blk) { nd_alt_close((uint32_t*)(uintptr_t)blk[3], blk + 1); blk[4] = (uint32_t)(uintptr_t)nd_alt_et_end(blk[2]); } /* NAT5A */
/* NAT5A, core 1: the cut table of a flat copy. A unit opens a new run when its class (1 VTX, 2 TRI1 or TRI2, 3 ND_NOP_A, 0 other) differs from the last one, and at every VTX. */
static uint32_t et_ua[ND_DLC_MAXOPS]; static unsigned et_n, et_c; static unsigned char et_on;
void nd_alt_et_begin(void) { if (et_on) return; et_on = 1; et_n = 0; et_c = 4u; }
void nd_alt_eput(uint32_t w0, uint32_t w1) {
    if (!et_on) { nd_alt_put(w0, w1); return; }
    const unsigned id = w0 >> 24, c = w0 == ND_NOP_A ? 3u : id == ND_FS_VTX ? 1u : (id == ND_FS_TRI1 || id == ND_FS_TRI2) ? 2u : 0u, cut = c != et_c || c == 1u;
    if (cut) st_hdr = NULL;
    nd_alt_put(w0, w1);
    if (et_n < ND_DLC_MAXOPS) et_ua[et_n] = cut ? (uint32_t)(uintptr_t)st_hdr : 0u;
    et_n++; et_c = c; }
static NdDs fl_sv[12]; static uint32_t* et_flat; /* NAT5T */
NdDs* nd_alt_flat_save(const NdDs* s, unsigned d) { fl_sv[d] = *s; return &fl_sv[d]; } /* NAT5T */
void nd_alt_flat(NdDs* sv, const NdNDev* nt) { /* NAT5T: the flat copy (mode 2) of a list with calls, from the saved state; its cut table waits in et_flat for nd_alt_et_end */
    const NdDs* const sa = alt_s; const unsigned char sr = nd_alt_raw_on; const unsigned char sl = nd_lsc_on; uint32_t ab[2];
    nd_lsc_on = 0; uint32_t* const br = nd_alt_open(); alt_s = sv; nd_alt_raw_on = 2; nd_alt_et_begin();
    nd_ds_pairs0(sv, nt->u, nt->nu);
    nd_alt_close(br, ab); nd_alt_raw_on = sr; et_flat = nd_alt_et_end(ab[1]);
    alt_s = sa; nd_lsc_on = sl; }
uint32_t* nd_alt_et_end(uint32_t end) { /* stream data: t[0] n, t[1 + i] the run header of cut unit i (else 0), t[1 + n] end. NULL: no copy */
    if (!et_on) { uint32_t* const fl = et_flat; et_flat = NULL; return fl; } /* NAT5T */
    et_on = 0;
    if (et_n >= ND_DLC_MAXOPS) return NULL;
    uint32_t* const t = (uint32_t*)nd_rec_data_st(4u * (et_n + 2u)); t[0] = et_n; memcpy(t + 1, et_ua, 4u * et_n); t[1u + et_n] = end; return t; }
/* D4b-3, D5: the nd_gbi.h redirect. The packet gMainGfxPos++ is taken back and the op recorded; the RDP syncs are dropped (the walker skips
 * them). A texture rectangle (its op word and the two RDPHALF words, written by one macro) is held until its last word and recorded as
 * NDC_TEXRECT. Any other packet (a local list) and the branch form of G_DL keep the word; G_ENDDL at the top level is dropped (NDC_END ends a
 * task and a custom gfx range). */
/* DIRECT D11a: a push G_DL whose target is a static state list (in the program image, not a map shape list; to its G_ENDDL at most 64 ops,
 * each a state op of the executor: no list, vertex, triangle, rectangle, image or record op) is recorded in line: G_PM_LST and the list's
 * ops without the RDP syncs. The replay ran such a list on the op executor (walk_call: ent_gdl refuses a list without triangles, nd_sg_try a
 * list outside the map shapes; nd_ops_run with the sync state kept); G_PM_LST carries its list start (gv_epoch, ent_skipgen). The list is
 * read here on the recorder side, the replay reads no list. Any other target keeps its G_DL. */
extern char __end__[];
extern u8 gMapShapeData[];
/* The class of a typed list word for rec_inline: 0 not a state op, 1 a state op, 2 a sync (dropped), 3 the list end. */
static unsigned st_kind(uint32_t w0) {
    const unsigned op = w0 >> 24;
    if (!nd_op_typed(op)) return 0u; /* HC4e4: no raw word in a typed list */
    if (op == ND_FS_END) return 3u;
    if (op == ND_FS_MISC) return (w0 & 0xffffffu) == (ND_FS_MISC_NOP << 16) ? 2u : 0u;
    return (op <= ND_FS_COMB || nd_op_tex(op) || (op >= ND_FS_MTX && op <= ND_FS_MOVEMEM)) ? 1u : 0u;
}
int nd_rec_inline(uint32_t a) {
    if (a < 0x00100000u || a >= (uint32_t)(uintptr_t)__end__ || (a & 7u) || a - (uint32_t)(uintptr_t)gMapShapeData < 0x40000u) return 0;
    const NdNDev* nt = nd_ntab_find((const void*)(uintptr_t)a);
    const uint32_t* w = nt ? nt->u : (const uint32_t*)(uintptr_t)a; /* GKEY2: the words of a list with a device entry come from the entry, its end at nu */
    unsigned n = 0;
    for (;; n++) {
        if (n == 64u) return 0;
        if (nt && n == nt->nu) break;
        const unsigned k = st_kind(w[2u * n]);
        if (k == 3u) break;
        if (!k) return 0;
    }
    { static const uint32_t lst[2] = { ND_FS_W0(ND_FS_MISC, ND_FS_MISC_LST << 16), 0 }; rec_op_t(lst); }
    for (unsigned i = 0; i < n; i++) if (st_kind(w[2u * i]) == 1u) nd_rec_nr(w[2u * i], w[2u * i + 1u]);
    return 1;
}
const uint32_t* nd_rec_pos(void) { nd_uq_sync(); return wp; } /* L1Q1 */
const uint32_t* nd_rec_mark(void) {
    rec_open();
    st_hdr = NULL; /* a range bound closes the state run: the range starts or ends at a command header */
    sh_all(); /* HC4b: a range replays elsewhere */
    nd_ds_mark(wp); /* NST2D: a range bound of the unit log */
    return wp;
}
void nd_rec_call(const uint32_t* a, const uint32_t* b) {
    rec_open();
    uint32_t* p = rec_take(4);
    ndc_n[NDC_CALL]++;
    p[0] = NDC_HDR(NDC_CALL, 1, 0);
    p[1] = (uint32_t)(uintptr_t)a;
    p[2] = (uint32_t)(uintptr_t)b;
    p[3] = 0;
    nd_ds_range(&nd_ds, a, b); /* NST2D: the range units into the core 1 state */
}
static __attribute__((cold, noinline)) void data_bad(unsigned bytes) {
    pm_log_e("ndc: inline data of %u bytes (most %u)", bytes, (CH_WORDS - 4u) * 4u);
    pm_fatal_stop("ndc: inline data too long");
}
void* nd_rec_data(unsigned bytes) {
    const unsigned units = (bytes + 7u) >> 3;
    if (2u + 2u * units > CH_WORDS - 4u) data_bad(bytes);
    rec_open();
    uint32_t* p = rec_take(2u + 2u * units);
    p[0] = NDC_HDR(NDC_JUMP, 0, 0);
    p[1] = (uint32_t)(uintptr_t)(p + 2u + 2u * units);
    return p + 2;
}
uint32_t* nd_rec_last_pay(void) { return napi_last; } /* NCONV1D1 */
void* nd_rec_data_st(unsigned bytes) { st_take = 1; void* p = nd_rec_data(bytes); st_take = 0; return p; } /* NCONV1D1: a state op (no dschk record, the shadow stays) */
void nd_sub_open(NdSub* s) {
    rec_open();
    s->br = rec_take(2);
    s->br[0] = NDC_HDR(NDC_JUMP, 0, 0);
    s->br[1] = 0;
    s->a = nd_rec_mark();
    nd_ds_sub_save(); nd_ds_lg_open(); /* NST2D */
}
void nd_sub_close(NdSub* s) {
    s->b = nd_rec_mark();
    s->br[1] = (uint32_t)(uintptr_t)s->b;
    s->e[0] = nd_ds.w.prim; s->e[1] = nd_ds.w.envc; s->e[2] = nd_ds.w.geom; /* TUB0: the end state of the recorded range (before the restore) */
    nd_ds_lg_close(); nd_ds_sub_restore(); /* NST2D */
}
static __attribute__((cold, noinline)) void subst_log(const NdSub* s) { /* TUB0: at most 8 lines per frame */
    static unsigned fr = ~0u, n; const unsigned f = pm_frame_count(); if (f != fr) { fr = f; n = 0; } if (n >= 8u) return; n++;
    pm_log_evt("subst f%u prim %08x %08x env %08x %08x geom %08x %08x", f, (unsigned)s->e[0], (unsigned)nd_ds.w.prim, (unsigned)s->e[1], (unsigned)nd_ds.w.envc, (unsigned)s->e[2], (unsigned)nd_ds.w.geom); }
void nd_sub_call(const NdSub* s) { nd_rec_call(s->a, s->b); /* TUB0: an end state other than the recorded one: the range drew with the snaps of nd_sub_open */
    if (__builtin_expect(pm_drec_now(), 0) && (nd_ds.w.prim != s->e[0] || nd_ds.w.envc != s->e[1] || nd_ds.w.geom != s->e[2])) subst_log(s); }
/* D10a: the end of a custom gfx range (build_custom_gfx): the replay of a range (nd_range_run) stops at its NDC_END. */
void nd_rec_end(void) {
    rec_open();
    uint32_t* e = rec_take(2);
    e[0] = NDC_HDR(NDC_END, 0, 0);
    e[1] = 0;
    nd_ds_mark(wp); /* NST2D: the range end bound */
}
/* D10a: the ops of a static list (a custom gfx list that a map script set, SetCustomGfx) recorded as commands, as the walker would run the
 * list: the syncs dropped, a texture rectangle as NDC_TEXRECT, a branch followed, a push G_DL kept as a state op (walk_call at replay), the
 * list ends at its G_ENDDL. A producer record in a static list is an error (logged, the list ends). */
static __attribute__((cold, noinline)) void list_bad(const uint32_t* g, unsigned n) {
    static int k;
    if (k++ < 4) pm_log_e("ndc: static list op %08x at %p after %u words not recorded", (unsigned)g[0], (const void*)g, n);
}
void nd_rec_list(const void* l) { /* DEL1A: the typed units of the list, no G_ translation */
    uint32_t kb[2u * 64u];
    const NdNDev* ke = nd_ntab_find(l);
    const uint32_t* g = (const uint32_t*)(ke == (const NdNDev*)l ? (const void*)nd_lkey_end(l, ke, kb, 64u) : l); /* CGFX: a moved key (NDN) */
    for (unsigned n = 0; n < 1024u; n++, g += 2) {
        const uint32_t w0 = g[0], w1 = g[1]; const unsigned op = w0 >> 24;
        if (!nd_op_typed(op)) { list_bad(g, n); return; } /* HC4e4: a static list is typed at compile time */
        if (op == ND_FS_END) return;
        if (IS_NOP(w0)) continue; /* a sync or a no-op */
        if (op == ND_FS_RECT && (w1 & ND_FS_RECT_TEX)) { nd_rec_texrect(w0, w1 & ~ND_FS_RECT_TEX, g[3], g[5]); g += 4; n += 2; continue; }
        if (op == ND_FS_CALL && (w0 & 1u)) { if (!is_host(w1)) { list_bad(g, n); return; } g = (const uint32_t*)(uintptr_t)w1 - 2; continue; } /* a branch */
        if (op == ND_FS_CALL && nd_rec_inline(w1)) continue;
        nd_rec_nr(w0, w1);
    }
    list_bad(g, 1024u);
}
const uint32_t* nd_rec_close(void) {
    rec_open();
    uint32_t* e = rec_take(2);
    e[0] = NDC_HDR(NDC_END, 0, 0);
    e[1] = 0;
    const uint32_t* h = task_head;
    task_head = NULL;
    return h;
}
/* PROF: the commands per op since the last take, and the stream high-water mark in KB (pm_phase.c ndc line). */
void nd_rec_cnt_take(unsigned o[NDC_N], unsigned* sw, unsigned* kb) {
    static unsigned last[NDC_N], last_sw;
    for (unsigned i = 0; i < NDC_N; i++) { unsigned v = ndc_n[i]; o[i] = v - last[i]; last[i] = v; }
    { unsigned v = ndc_sw; *sw = v - last_sw; last_sw = v; }
    *kb = (hw_units * 4u + 1023u) >> 10;
}
/* NDR0A: the commands of every kind since the start (nd_snap_mesh takes a new snapshot when it changes). */
unsigned nd_rec_cmds(void) { return ndc_n[NDC_MODEL] + ndc_n[NDC_SPR] + ndc_n[NDC_ENT] + ndc_n[NDC_NAPI] - ndc_snapc + ndc_n[NDC_CALL]; }

static __attribute__((cold, noinline)) void run_bad(uint32_t h, const uint32_t* p) {
    static int n;
    if (n++ < 4) pm_log_e("ndc: bad command %08x at %p", (unsigned)h, (const void*)p);
}
__attribute__((weak)) void nd_snap_mesh(void) {} /* NDR0E2: strong in nd_snap.c; weak for the host units that link nd_rec.c */
__attribute__((weak)) void nd_snap_task(void) {} /* NAT2J: host units link nd_rec.c without nd_snap.c */
__attribute__((weak)) void nd_snap_ctx(void) {} /* PERF1 */
__attribute__((weak)) void nd_snap_rect(void) {} /* NDR1C */
__attribute__((weak)) void nd_snap_alt(const NdDs* s, int rect) { (void)s; (void)rect; } /* NWS4A: strong in nd_snap.c; the host units record no snap */
__attribute__((weak)) void nd_ndev_rec(const uint32_t* r) { (void)r; } /* DRAWFIX: strong in nd_walk.c */
__attribute__((weak)) void nd_msnap_rec(uint32_t* p, unsigned units) { (void)p; (void)units; } /* NREC1A */
__attribute__((weak)) void nd_msnap_pre(const NdDs* s) { (void)s; } /* NAT2C */
__attribute__((weak)) void nd_msnap_take(const NdDs* s, NdMSnap* m) { (void)s; memset(m, 0, sizeof *m); } __attribute__((weak)) void nd_snap_dec_only(void) {} __attribute__((weak)) int pm_drec_now(void) { return 0; } __attribute__((weak)) void nd_snap_sv(uint32_t o[4]) { memset(o, 0, 16u); } __attribute__((weak)) unsigned nd_tex_gen(void) { return 0u; } /* DO1: the host units link nd_rec.c without nd_snap.c and nd_tex.c */
__attribute__((weak)) void nd_lsc_begin(void) {} /* NREC2 */
__attribute__((weak)) void nd_lsc_end_at(uint32_t* dst) { (void)dst; } /* NREC2 */
__attribute__((weak)) void nd_lsc_begin_v(unsigned v) { (void)v; } /* NREC4 */
__attribute__((weak)) void nd_snap_vprim(unsigned v) { (void)v; } __attribute__((weak)) void nd_pbeg_run(const uint32_t* r) { (void)r; } __attribute__((weak)) void nd_pdraw_run(const uint32_t* r) { (void)r; } __attribute__((weak)) void nd_pend_run(const uint32_t* r) { (void)r; } /* NAT5E */
unsigned char nd_snap_arm __attribute__((weak)); /* NDR0A: strong in nd_snap.c; weak so the host units that link nd_rec.c need no nd_snap.c */
unsigned char nd_snap_live __attribute__((weak)); /* NDR1C */
__attribute__((weak)) int pm_ph_on; __attribute__((weak)) void pm_gpu_ndt_push(void) {} __attribute__((weak)) void pm_gpu_ndt_pop(int k) { (void)k; } /* NAT8A */ /* strong in pm_phase.c, pm_gpu.c */
unsigned pm_mq_run __attribute__((weak)); __attribute__((weak)) void pm_mq_cut_do(unsigned r) { (void)r; } /* L1C0A: strong in pm_gpu.c */
const uint32_t* nd_stream_cur; /* POSTFAIL2 (debug tool): the stream command that runs now (core 0); gbi_cold_bad_vp (nd_walk.c) logs it */
/* POSTFAIL2: the context of the chain whose chunk holds p (*chunk: its index), else -1. Cold: the bad viewport log only. */
int nd_rec_where(const void* p, unsigned* chunk) {
    for (unsigned k = 0; k < 2u; k++)
        for (unsigned i = 0; i < chain[k].nch; i++)
            if ((const uint32_t*)p >= chain[k].ch[i] && (const uint32_t*)p < chain[k].ch[i] + CH_WORDS) { *chunk = i; return (int)k; }
    return -1;
}
int nd_rec_ctx(void) { return rec_ctx; } /* POSTFAIL2: the chain core 1 records into now */
static void stream_run(const uint32_t* p, const uint32_t* stop) {
    for (;;) {
        __builtin_prefetch(p + 16); /* HC9B: the stream 64 B ahead (no hardware prefetcher on the ARM11) */
        if (p == stop) { pm_mq_cut(1u); return; } /* L1C0A */
        const uint32_t h = p[0];
        if ((h >> 24) != NDC_MODEL && (h >> 24) != NDC_JUMP) pm_mq_cut(0u); /* L1C0A: any command but a model record ends the run */
        nd_stream_cur = p;
        { const unsigned op = h >> 24; if (op != NDC_JUMP && op != NDC_TEXRECT && op != NDC_SPR && (op != NDC_NAPI || !(h & 1u))) nd_snap_arm = nd_snap_live = 0; } /* NDR0A: a command but the native runs disarms the snapchk; NDR3: a snap-taking record keeps the arm */ /* NAT6F: no NRUN record */
        switch (h >> 24) {
        case NDC_END: return;
        case NDC_JUMP: p = (const uint32_t*)(uintptr_t)p[1]; continue;
        case NDC_MODEL: nd_walk_rec_model((const NdW2*)(p + 2)); break;
        case NDC_SPR: nd_walk_spr((const NdW2*)(p + 2)); break;
        case NDC_ENT: nd_walk_ent((const NdW2*)(p + 2), (h >> 16) & 0xffu); break;
        case NDC_TEXRECT: nd_texrect_run(p); break;
        case NDC_NAPI: ((NdNapiRun)(uintptr_t)p[1])(p + 2); break;
        case NDC_CALL: nd_ds_rpl++; stream_run((const uint32_t*)(uintptr_t)p[1], (const uint32_t*)(uintptr_t)p[2]); nd_ds_rpl--; break;
        default: run_bad(h, p); return;
        }
        p += 2u + 2u * ((h >> 16) & 0xffu);
    }
}
void nd_stream_run(const uint32_t* p) { stream_run(p, NULL); }
unsigned char nd_alt_cls; unsigned char nd_ent_rsn; unsigned nd_entn[64], nd_entw[64]; /* ALT2C: entity copy runs and words by reason */ static unsigned char altx_d; /* PERF0: core 0, the caller class (1 model, 2 entity) and the nesting depth */
void nd_alt_run(const uint32_t* ab) { if (!altx_d) { const unsigned w = nd_wdiff(ab[0], ab[1]); nd_altw[4] += w; if (nd_alt_cls) nd_altw[4u + nd_alt_cls] += w; if (nd_alt_cls == 2u) { nd_entn[nd_ent_rsn & 63u]++; nd_entw[nd_ent_rsn & 63u] += w; } } altx_d++; nd_ds_rpl++; stream_run((const uint32_t*)(uintptr_t)ab[0], (const uint32_t*)(uintptr_t)ab[1]); nd_ds_rpl--; altx_d--; } /* NAT5R; PERF0 */
