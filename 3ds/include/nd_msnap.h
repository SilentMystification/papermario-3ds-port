/* nd_msnap.h: the model snap (NREC1A, design_nstate.md section 6). Core 1 copies the render inputs of nd_ds into the stream after each
 * model record (flag bit 0 of the NDC_MODEL arg). Core 0 compares them with the walker inputs of model_draw (nd_recs.c, switch snapchk). */
#ifndef ND_MSNAP_H
#define ND_MSNAP_H
#include <stdint.h>
#include "nd_snap.h"
#include "nd_ds.h"
#define ND_MSNAP_MAGIC 0x4d534e50u
typedef struct NdMSnap {
    uint32_t magic, prim, prim_lod, omh, oml, kh, kl, tss, geom, cw0, cw1, fogc, blendc, envc;
    uint32_t k_omh, k_oml, k_kh, k_kl, k_geom, k_pad; /* NAT2C: core 1 state before the record (model key B) */
    uint32_t d_plan, d_mode5, d_vtx, d_vtxname, d_t1, d_primz; /* NAT2K: core 1 combine decision words (plan_on, mode5, plan vtx, vtxname, uses_tex1); NAT4H: d_primz prim_z of core 1 after the record */
    uint32_t d_fogf, d_texon, d_dual, d_pad2; /* NC0V: core 1 after the record; STATELEAK: d_dual the dual_on of the record's snap */
    /* ORDER3: the light table, look-at vectors and viewport of core 1 at the record (nd_msnap_take from nd_ds); nd_msnap_gvc reads these, not the walker */
    NdLight lt[9];             /* 54 B */
    uint8_t lt_n; int8_t lk[2][3]; uint8_t pad_l[3]; /* 10 B with pad: lt_n is nd_ds.lt_n (capped at 7 by nd_ds.c) */
    float vp[4];               /* 16 B: vp_sx, vp_sy, vp_tx, vp_ty */
    NdSnapBind b[2];
} NdMSnap;
_Static_assert(sizeof(NdMSnap) % 8u == 0u, "units");
#define ND_MSNAP_U ((unsigned)(sizeof(NdMSnap) / 8u)) /* NREC1B: the snap in 8-byte units */
void nd_msnap_take(const NdDs* s, NdMSnap* m);
unsigned nd_msnap_diff(const NdMSnap* a, const NdMSnap* b, const char** nm, int max, int* nb);
void nd_msnap_rec(uint32_t* p, unsigned units);
void nd_msnap_pre(const NdDs* s); /* NAT2C */
void nd_msnap_recleak(void); /* ORDER3: PMDL("recleak") counter: record values against the walker at draw time */
#endif
