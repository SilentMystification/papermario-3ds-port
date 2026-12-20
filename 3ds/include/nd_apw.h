/* nd_apw.h: the applied snap (nd_ap, nd_snap.c) for the files that do not include nd_int.h (pm_gpu.c). NWS4B */
#ifndef ND_APW_H
#define ND_APW_H
#include <stdint.h>
enum { NDAPW_W0, NDAPW_W1, NDAPW_OH, NDAPW_OL, NDAPW_PRIM, NDAPW_PLOD, NDAPW_ENV, NDAPW_FOGC, NDAPW_DUAL, NDAPW_UT1, NDAPW_KH, NDAPW_KL };
uint32_t nd_apw(int k); /* one word of the snap core 0 applied last */
struct NdLight;
typedef struct NdGvC { uint32_t w0, w1, env, oml, primz; int use_t1, dual_on; uint32_t fogf; int tex_on; int fogmix; /* FOGMIX1: fogmix is the fog factor switch of the draw (its own mix kind 2), set by the caller, never read from a walker global here. NWS4C: the combine inputs of pm_gbi_gv_at: the applied snap (nd_apw_gvc) or the model snap (nd_msnap_gvc) */
    int comb5, plan_active; unsigned plan_vtx; unsigned char plan_vtxname; /* ORDER2: the plan (comb_mode5, plan_active, cur_plan) at the caller */
    float vp[4]; /* ORDER2: the viewport scale and translation at the caller */
    int tile_x0, tile_y0; float tile_fx, tile_fy; /* ORDER2: the bound tile origin and fraction at the caller (nd_bo) */
    int shs, sht; /* ORDER2: the tile shifts of the tile of use_t1 at the caller (ND_BSH) */
    const struct NdLight* lt; unsigned lt_n; const int8_t (*lk)[3]; /* ORDER2: the light table at the caller */
} NdGvC; /* ORDER2: pm_gbi_gv_at reads only this record and its arguments. The callers (nd_apw_gvc, nd_msnap_gvc) fill it at the same point the walker read it before */
void nd_apw_gvc(NdGvC* c); void nd_msnap_gvc(NdGvC* c);
struct NdSnapBind; extern const struct NdSnapBind* nd_bsrc; /* NC0C: the tile blocks the binds read (nd_snap.h) */
const struct NdSnapBind* nd_apw_b(void); void nd_bsrc_chk(const struct NdSnapBind* b, unsigned site);
#endif
