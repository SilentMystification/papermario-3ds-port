/* nd.h: native draw state, frame driver, matrices (plan_native_system 2.5, S1-2 and S1-4). The record array and the LEGACY bridge are deleted (S10-2). */
#ifndef ND_H
#define ND_H

#include <stdint.h>
#include <stddef.h>
#include "pm_gpu.h"

#ifdef __arm__
#define ND_HOTD __attribute__((section(".data.pmhot"))) /* same section as PM_HOTD in pm_port.h */
#else
#define ND_HOTD
#endif

enum {
    ND_DRAW_IDX = 0, /* later rows: indexed static mesh */
};

void nd_frame_begin(void); /* once per gbi task: the ndst debug line */

/* NDMTX (S1-4). Walker matrix stack (the RSP depth is 10), projection, N64 unpack, per-eye matrix pool. */
#define ND_MV_DEPTH 10
#define ND_MTX_MAX 512
/* INTERIOR: nd_tex.c descriptor table, blocks and hash slots (a power of two; a full table is flushed) */
#define ND_TEX_N 1024u
#define ND_TEX_IDX 2048u
#define ND_MTX_PUSH 1u /* values of G_MTX_PUSH, G_MTX_LOAD, G_MTX_PROJECTION */
#define ND_MTX_LOAD 2u
#define ND_MTX_PROJ 4u
extern float nd_mv[ND_MV_DEPTH][4][4];
extern int nd_mv_sp;
extern float nd_mv_k[ND_MV_DEPTH][4][4]; /* INTERPB1: twin stack of the key frame matrices, valid in the t = 0.5 pass */
extern float nd_proj_k[4][4];
uint32_t nd_anchor_shift(uint32_t w, int dx4, int dy4); /* INTERP3: a texrect word moved by dx4, dy4 quarter pixels */
void nd_anchor_px(int q, int* x0, int* y0, int* x1, int* y1); /* INTERP9: two corners in q units (1 pixel, 4 quarter pixels) mapped by the L and K modelview of the t = 0.5 pass */
void nd_anchor_tr_words(uint32_t* w0, uint32_t* w1); /* INTERP9: the two words of a texture rectangle (xh, yh in w0; xl, yl in w1) mapped in quarter pixels */
int nd_anchor_scaled(void); /* INTERP9: 1 when the top modelview size differs from the key size */
extern unsigned nd_scroll_cur; /* INTERP10: the scroll slot of the rectangle being recorded (nd_rec.c) */
int pm_scroll_shift(unsigned slot, int* ds, int* dt); /* INTERP10: the t = 0.5 texture shift of a scroll slot (pm_interp.c, weak in nd_rec.c) */
/* INTERP10: add (ds, dt) to the texture s (high 16 bits) and t (low 16 bits) of a texrect hs word, each mod 2^16 */
static inline uint32_t nd_scroll_hs(uint32_t hs, int ds, int dt) { return ((((hs >> 16) + (uint32_t)ds) & 0xffffu) << 16) | ((hs + (uint32_t)dt) & 0xffffu); }
int nd_anchor_dxy(int repl, int* dx4, int* dy4); /* INTERP3: the HUD anchor shift in quarter pixels, L minus K modelview translate; 0 when repl is 0 or no shift */
extern float nd_proj[4][4];
extern float nd_proj_wn; /* EYECW: |xyz of the w column of nd_proj|, 0 for an orthographic projection; the stereo convergence is conv * nd_proj_wn */
void nd_mtx_ident(float m[4][4]);
void nd_mtx_mul(float c[4][4], const float a[4][4], const float b[4][4]);
void nd_mtx_unpack(const uint32_t* n64, float d[4][4]);      /* 16 words of an N64 Mtx */
void nd_mtx_reset(void);                                     /* projection and stack bottom to identity, stack empty */
void nd_mtx_load(const float in[4][4], unsigned flags);      /* push (when flagged), then load or premultiply into the top or the projection */
void nd_mtx_load_tw(const float in[4][4], const float ink[4][4], unsigned flags); /* INTERPB1: nd_mtx_load plus the twin (ink 0: none) */
void nd_mtx_combine_k(float c[4][4]);
void nd_mtx_twin_sync(void);
void nd_mtx_pop(unsigned count);                             /* count 0 pops one */
extern float nd_eye_cull_e, nd_eye_cull_k; /* STEREO: nd_geom.c, the x margin of the clip and box tests (0 in a mono frame) */
void nd_mtx_combine(float c[4][4]);     /* modelview x projection (STEREO: the eye shift is added by the vertex shader) */
void nd_mtx_cmul(float o[16], const float a[16], const float b[16]); /* citro3d Mtx_Multiply */
void nd_mtx_pcomp(float o[16], const float post[16], const float game[4][4]); /* pcomp = post x game */

/* S1-5 (fps60): during the t = 0.5 pass (pm_interp_repl) a G_MTX loads the interpolated replacement of the game matrix at src (pm_interp_find) instead of the N64 words.
 * Returns 1 and fills in[4][4] when a replacement exists, else 0 (the caller unpacks the N64 words). */
int nd_mtx_replace(const void* src, float in[4][4]);

/* Light block (the pm5 vertex shader layout, PmFx): lflag[0] = lit, lflag[1] = texgen, amb = slot n, col and dir of up to 7 lights (dir / 127), look-at vectors lk (/ 127).
 * lt: the RSP light table (slot n is the ambient light), n lights. Fog is not set here. */
typedef struct NdLight { uint8_t col[3]; int8_t dir[3]; } NdLight;
void nd_lights(PmFx* fx, int texgen, const NdLight* lt, unsigned n, const int8_t lk[2][3]);

/* NDGV (S3N-1): the draw parameters of a raw triangle, moved from the former pm_gbi.c gv_params_calc. nd_gv_params is pure: the caller reads the walker values into
 * NdGvIn (the flags are the walker's own tests, written out by the caller), so the walker and the native model path call one function. */
typedef struct NdGvP { float uvso[4], vp[4], cm[4], ca[4], zm[2]; int boost; PmFx fx; int fxon; } NdGvP;
typedef struct NdGvIn {
    uint32_t tss;                       /* texture scale word pair (s in the high half) */
    int lighting, texgen, fog;          /* geometry mode bits G_LIGHTING, G_TEXTURE_GEN, G_FOG */
    int comb5, plan_active, plan_vtx_ok, alpha_shade; /* ENV rule, plan rule (vtxname not SHADE or NONE), alpha 255 rule */
    int boost;                          /* the second cycle boost (caller: dual on and the comb2 operands match) */
    int primz; unsigned prim_z;         /* depth source is PRIM (omode bit), the primitive depth word */
    uint32_t envc, plan_vtx;            /* ENV colour, plan vertex colour, RGBA8 words */
    float en[4], vc[4];                 /* the same two colours, unpacked 0..1 (the caller unpacks) */
    int tw, th;                         /* texture size (pm_tex_size, at least 1) */
    unsigned shs, sht;                  /* tile shift s and t of the tile in use */
    int tex_on;
    float vp[4];                        /* viewport scale x y, translate x y */
    int tile_x0, tile_y0; float tile_fx, tile_fy;
    int fogmix, zc_ok;                  /* fogmix: fog mix on and G_FOG; zc_ok: the caller's pm_gpu_gv_zcoef result (only read when fogmix) */
    float za, zb;
    int fog_fm, fog_fo;
    const NdLight* lt; unsigned lt_n; const int8_t (*lk)[3];
} NdGvIn;
void nd_gv_params(const NdGvIn* in, NdGvP* o);
float nd_shift_mul(unsigned n);     /* tile shift to scale: 1 for 0, 1 / 2^n for n up to 10 */
float nd_prim_clip_z(unsigned prim_z);


/* S3N-1 (B5, B6): a render mode list (ModelRenderModes[i], NdW2 pairs ending in G_ENDDL) as a native state. ok 1 only when the list has SETOTHERMODE_H/L ops
 * alone and writes every bit nd_render_state reads. Then r is the render state of the list (depth_img 0). nd_mode_compile returns m->ok. */

/* NDTEX (S1-6): texture descriptor to a texture block id. cms, cmt: the G_SETTILE wrap flags (bit 0 mirror, bit 1 clamp), masks, maskt: the tile mask exponents.
 * The tile shift is not a texture unit word: it goes to the uv offset and scale of the draw. */
typedef struct NdTexDesc {
    const void* img;                 /* raster */
    const void* pal;                 /* palette (TLUT) or NULL */
    uint8_t fmt, siz, cms, cmt, masks, maskt;
    uint16_t w, h, pal_n, stride;
    uint8_t pad[2];
} NdTexDesc;
_Static_assert(sizeof(void*) != 4 || sizeof(NdTexDesc) == 24, "NdTexDesc has no padding on the 32 bit target");
int nd_r13_texonly(const uint32_t* aw, unsigned n, uint32_t* cw, int* has_cb); /* MDL-1: the R13 list is a texture block */ /* MDL-1: the tile 0 descriptor of an R13 texture block */
uint32_t nd_tex_wrap_of(unsigned cm, unsigned mask);
uint32_t nd_tex_wrap_final(int shr, unsigned mirror, uint32_t wrap);
uint32_t nd_tex_param(uint32_t param, unsigned filter, uint32_t ws, uint32_t wt);
uint32_t nd_tex_dim(unsigned w, unsigned h);
void nd_tex_reset(void);
unsigned nd_tex_gen(void);                   /* PERF2: the reset generation of the block ids */
int nd_tex_get(const NdTexDesc* d);          /* block id, loading the image through pm_tex.c on a miss; -1 when it fails or the table is full */
const uint32_t* nd_tex_block(int id);        /* dim, param, lodParam, data address >> 3 */
int nd_tex_have(const NdTexDesc* d); /* L1C0A: the table lookup of nd_tex_get, no load; -1: not in the table */
/* S3N-1 (B4): the texture descriptor of a map model handle, set once when load_texture_impl builds the handle (model.c, TARGET_3DS). S3L-2: the desc is the tile 0 facts for every
 * extra form (mipmaps, aux). Only a handle with no raster, zero size or a 32 bit format stays unset (nd_tex_handle_desc returns NULL: the walker draws them). masks and maskt are INTEGER_LOG2 of the size (the same macro as make_texture_gfx). */
void nd_tex_handle_set(int index, const void* gfx, const void* raster, const void* palette, unsigned w, unsigned h, unsigned fmt, unsigned siz,
                       unsigned wrap_w, unsigned wrap_h, unsigned masks, unsigned maskt, unsigned extra, int has_aux);
/* the descriptor of handle index when its list (gfx) is the one set; NULL otherwise */
const NdTexDesc* nd_tex_handle_desc(int index, const void* gfx);
unsigned nd_tex_handle_extra(int index, const void* gfx); /* MDL-5a: the header extraTiles of a handle (9 none) */
extern unsigned nd_mdl_cur_x;
int nd_tex_handle_miss(int index, const void* gfx); /* S3L-2: fallback code of a handle with no desc (9 form, 10 index or gfx) */

/* CORE-2a-2: the texture and tile state types (moved from the former pm_gbi.c; layout unchanged). */
typedef struct NdTst {
    unsigned timg_fmt, timg_siz; int timg_stride;
    /* V09: the source of each LoadTile by TMEM word. A tile 1 window that is set again later (chapter_change strips) still reads
     * the image that was loaded to its TMEM address, not the image of the load that came last. */
    struct { unsigned tmem; const void* img; int stride, x, y; } ldrec[4];
    /* V13: a block load keeps its image and TMEM range. A half-height aux tile (tile 1 at TMEM + half) reads the second half. */
    struct { unsigned tmem, bytes; const void* img; } blk[4];
    unsigned tile_tmem[8], tile_pal[8];
    int tile_sz[8][4];
    unsigned comb2_a, comb2_b, comb2_c, comb2_d, comb2_aa, comb2_ab, comb2_ac, comb2_ad;
    unsigned comb_aa, comb_ab, comb_ac, comb_ad;
    unsigned tile_wrap[8][4];
    unsigned tile_shift[8][2]; /* V12: G_SETTILE shifts (s, t) of each tile */
    unsigned tile_fmt[8], tile_siz[8];
    unsigned comb_a, comb_b, comb_c, comb_d;
} NdTst;
typedef struct NdTd {
    int valid;
    const uint8_t* src;
    unsigned fmt, siz;
    int w, h, stride, x0, y0, pal_n;
    const void* pal;
} NdTd;
/* CORE-2a: the walker state (one state, read and written by the walker ops in the former pm_gbi.c and by the record setters). */
typedef struct NdWs {
    unsigned geom;                     /* geometry mode */
    unsigned omode_h, omode_l;         /* other mode high and low */
    unsigned prim;                     /* primitive colour */
    unsigned envc;                     /* env colour */
    unsigned fill;                     /* fill colour */
    unsigned prim_z;                   /* G_SETPRIMDEPTH, 15 bit */
    uint32_t om_kh, om_kl;             /* B8: other mode bits the state has a value for (SETOTHERMODE sets them) */
    uint32_t prim_lod;                 /* G_SETPRIMCOLOR w0 low 16 bits (m and l) */
    int tex_on;
    const void* timg;
    const void* tlut;
    int tlut_n;
    int tile_x0, tile_y0;
    float tile_fx, tile_fy;
    int cur_tile, use_t1;
    unsigned tex_ss, tex_ts;
    uint32_t segbase[16];
    unsigned comb_w0, comb_w1;
    NdTst tst1;
    NdTd td[2];
} NdWs;
/* NWS3: the core 0 draw state (the RSP and texture state the native records write). NdWs above stays the core 1 field model (NdDs.w). */
typedef struct NdTxw { const void* timg; const void* tlut; int tlut_n; NdTst tst1; NdTd td[2]; } NdTxw; /* NC0T2: the texture register: the TMEM model the recorded texture units build on core 0 (bind fallback of static calls and the glyph, TMEM rects); class C */
extern NdTxw nd_txw;
typedef struct NdGm { unsigned omh, prim, env, plod, cw0, cw1, k4; } NdGm; /* NC0M: the last values the walker sent to the GPU setters (class C memo) */
extern NdGm nd_gm;
void nd_words(NdWs* s, const unsigned* w, unsigned n); /* reference decode (host tests): n word pairs (NdW2) into s. Not called during the walk. */

/* NDDLC (S3-1): a static display list (a map shape list) compiled once into an NdObj. A group starts at a G_VTX at slot 0 after triangles, so a group reads only the vertices
 * it loads itself. The compiler keeps the box of the object coordinates per group, the geometry mode ops with the triangle index they apply before, the Vtx copies
 * (flag 0, a palette index 0) and the triangle indices into those copies. Moved from the DLC compile code (the former pm_gbi.c dlc_compile) and dlc_static_build. Returns a refusal reason, NDR_OK when compiled. */
enum { NDR_OK, NDR_OP, NDR_SLOT, NDR_VTX, NDR_LONG, NDR_FULL }; /* NDR_FULL: the vertex or index pool has no room (the list itself is fine) */
#define ND_DLC_MAXOPS 4096u
#define ND_DLC_MAXGRP 1024u
#define ND_DLC_MAXGOP 2048u
typedef struct NdGrp {
    int16_t lo[3], hi[3];       /* box of the object coordinates of the vertices the group loads */
    uint16_t nvtx, ntri;        /* vertices loaded, triangles kept (a triangle on a dead slot is dropped) */
    uint16_t ng;                /* geometry mode ops inside the group */
    uint32_t op0, op1;          /* op range of the group in the source list */
    uint32_t am, om;            /* geometry mode and-mask and or-value at the group start, relative to the list entry */
    uint32_t vbase, ibase, gbase; /* first vertex in obj->vtx, first index in obj->idx, first geometry op in obj->gop */
    uint8_t tsv_exit;           /* the last op of the group was a triangle */
} NdGrp;
typedef struct NdObj {
    uint32_t nops, exit_am, exit_om;
    uint16_t ngrp;
    NdGrp* grp;
    uint32_t (*gop)[2];         /* per geometry op: and-mask, or-value */
    uint16_t* gat;              /* per geometry op: the triangle index (inside its group) it applies before */
    uint32_t ngop;
    uint8_t* vtx;               /* 16 byte Vtx copies, flag word 0 */
    uint32_t nvtx;
    uint16_t* idx;              /* triangle corner indices (3 per triangle): vertex numbers of the pool, vfirst + the copy number */
    uint32_t nidx;
    unsigned vfirst;            /* vertex number of vtx[0] in the vertex pool (0 for a malloc object) */
    uint8_t pooled;             /* vtx and idx belong to the pools, nd_dlc_free does not free them */
    uint32_t nins;              /* SEAMFIX: T points inserted (env tp) */
} NdObj;
typedef struct NdDlcEnv {
    const void* (*vtx)(uint32_t w1, unsigned n); /* the n Vtx (16 bytes, host order) at the list address w1, or NULL when it is not shape data */
    uint8_t* (*valloc)(unsigned nvtx, unsigned* first); /* optional: room for nvtx Vtx copies in the vertex pool, first = its first vertex number; NULL return refuses */
    uint16_t* (*ialloc)(unsigned nidx);                 /* optional: room for nidx indices in the index pool; NULL return refuses (both NULL: malloc) */
    const struct NdTp* tp; unsigned ntp;                /* SEAMFIX: optional T points of this list (nd_seam table order). A receiver triangle is split through them: a fan from the
                                                           opposite corner (one edge) or from the centroid (more edges); the new Vtx is the T position, tc and colour interpolated, flag 0 */
    void* ctx;                                          /* PARCONV: passed to vtx_c, valloc_c and ialloc_c (a converter worker's context); unused by the other callbacks */
    const void* (*vtx_c)(void* ctx, uint32_t w1, unsigned n);      /* PARCONV: when set, used instead of vtx */
    uint8_t* (*valloc_c)(void* ctx, unsigned nvtx, unsigned* first); /* PARCONV: when set, used instead of valloc */
    uint16_t* (*ialloc_c)(void* ctx, unsigned nidx);               /* PARCONV: when set, used instead of ialloc */
    struct NdDlcScratch* scr;                           /* PARCONV: the group and op scratch of the compile; NULL: the static scratch of nd_dlc.c (the runtime) */
} NdDlcEnv;
/* PARCONV: the scratch of one nd_dlc_compile call (tg, tgop). A caller that compiles on two threads gives each its own. */
typedef struct NdDlcScratch { NdGrp tg[ND_DLC_MAXGRP]; uint32_t tgop[ND_DLC_MAXGOP][2]; } NdDlcScratch;
int nd_dlc_compile(NdObj* o, const uint32_t* list, const NdDlcEnv* env); /* list: word pairs in host order, up to G_ENDDL */
void nd_dlc_free(NdObj* o);

/* SEAMFIX: the map-wide T-point table (nd_seam.c, pure C, host safe). A T point is a vertex of the map mesh that lies inside a boundary edge of another triangle
 * (within eps, int64 tests in world space): the PICA tests the pixel centre, so the gap or the T-junction shows as a line or pinholes where the N64 coverage healed it.
 * The table covers the lists drawn under an identity or an integer translation matrix (shape tree, group transformMatrix); positions in the receiver list's object
 * coordinates. Entries per list sorted by raw triangle ordinal (every triangle of a TRI1/TRI2 op in list order), edge (0 v0-v1, 1 v1-v2, 2 v2-v0), distance from the edge start. */
typedef struct NdTp { int16_t p[3]; uint16_t tri; uint16_t edge; } NdTp;
typedef struct NdSeamList { uint32_t addr; int32_t t[3]; uint32_t first; uint16_t cnt; uint8_t cls, ok; } NdSeamList; /* cls 0 identity, 1 integer translation t, 2 other; ok: compilable ops, one transform */
typedef struct NdSeamTab {
    unsigned nlist; NdSeamList* list;  /* every list of the shape tree, sorted by addr */
    unsigned ntp; NdTp* tp;            /* the T points handed to the compiler */
    unsigned tp_all, tp_id, tp_int, tp_mtx, skip_ref; /* found; inserted into identity lists, integer translation lists, lists under their own matrix (split in object space); refused: receiver list not compilable */
    unsigned ntri, nvert, nbedge, nl_cls[3], far; /* triangles, distinct positions, boundary edges, lists per class, triangles beyond 8192 units */
} NdSeamTab;
#define ND_SEAM_EPS2X 3   /* eps = 1.5 units, as 2 * eps */
int nd_seam_build(NdSeamTab* t, const uint8_t* buf, unsigned size); /* buf: the fixed shape file (host pointers inside buf, host order Vtx and Mtx words). 0 ok, -1 no memory */
void nd_seam_free(NdSeamTab* t);
const NdSeamList* nd_seam_find(const NdSeamTab* t, uint32_t addr);
/* the detection core on any triangle soup (the builder uses it; the host test runs it on compiled output) */
typedef struct NdSeamSoup NdSeamSoup;
NdSeamSoup* nd_seam_soup_new(unsigned maxtri);
int nd_seam_soup_list(NdSeamSoup* s, uint32_t addr, int cls, const int32_t t[3], int ok); /* returns the list number, -1 when full */
void nd_seam_soup_tri(NdSeamSoup* s, int list, unsigned ord, const int32_t w[3][3], const int32_t lc[3][3]); /* w: world positions; lc: the same corners in object coordinates */
int nd_seam_soup_finish(NdSeamSoup* s, NdSeamTab* t); /* detects, fills t (lists and T points), frees s. 0 ok, -1 no memory */
/* S6-2a: the texture state of an entity model display list, decoded from its words (pure, host safe). The walker's tile 0 state at the end of the list
 * (SETTIMG, SETTILE tile 0, SETTILESIZE tile 0, LOADBLOCK tile 0, and for a CI format the LOADTLUT of the palette bank on tile 7). Returns a code:
 * NDTX_NONE no texture op; NDTX_OK one bind, native-ready; NDTX_MULTI more binds (the end state is decoded, not native-ready); the others are fallbacks
 * (NDTX_TIMG, NDTX_TILE, NDTX_WIN, NDTX_PAL, NDTX_NOLB, NDTX_NOBIND). Fields are valid for NDTX_OK and NDTX_MULTI only. pal is NULL and pal_n 0 when not CI. */
enum { NDTX_NONE, NDTX_OK, NDTX_TIMG, NDTX_TILE, NDTX_MULTI, NDTX_WIN, NDTX_PAL, NDTX_NOLB, NDTX_NOBIND, NDTX_N };
typedef struct NdTexDec { const void* img; const void* pal; unsigned fmt, siz, w, h, stride, pal_n, cms, cmt, masks, maskt, bad_op; } NdTexDec; /* bad_op: op << 8 | tile of the first NDTX_TILE op (diagnostic) */
int nd_dlc_tex_decode(const uint32_t* l, NdTexDec* o);

/* NDEMIT (S3 M3): the command words of one raw draw (pm4 program: static or ring Vtx with the palette matrix at entry 0), written from native data. The PICA command format is
 * [parameter][header][extra parameters][pad]: header bits 0-15 register, 16-19 byte mask, 20-27 extra count, bit 31 consecutive registers. Only the parts that differ from
 * the shadow (what the GPU holds after the last emitted draw) are written; a shadow reset writes everything. The vertex shader program, the attribute and buffer
 * configuration and the frame state stay with citro3d (set up once before the first native draw). Verified against the real command stream (nd_emit_test). */
typedef struct NdUnit { uint32_t dim, param, lod, addr, type, force; } NdUnit; /* dim 0: unit off. addr = physical address >> 3, type = the texture format word. force: write the block and clear the texture cache even when the words equal the shadow (another texture or new texels under the same address, as a citro3d rebind) */
/* PERF2 step 3: the pm5 block of a model range (program 5: light, fog and texgen block, the normal rows of palette entry 0), out of NdDraw behind p5 */
typedef struct NdPm5 { PmFx fx; float nrm[3][4]; } NdPm5;
typedef struct NdDraw {
    /* PERF2 step 3: the hot header first (the first 64 bytes: what nd_emit_draw and the submit read for every draw) */
    int tmpl;                 /* nd_tmpl id: effect, depth, blend and TEV words */
    uint32_t idx_word;        /* index buffer address word (register 0x227) */
    uint32_t nidx;            /* index count */
    uint16_t loc_pal, loc_var; /* vertex shader float uniform locations: palette entry 0 (entries 4 apart), then uvso, cmul, cadd, zmix (4 vec4 in a row) */
    uint16_t loc_uvx, loc_nzo; /* SGEN-2: the unit 1 uv map (written when has_uvx); FB-2: the noise offset (written when has_nzo) */
    uint16_t npal;            /* palette entries */
    uint8_t has_buf, has_uvx, has_nzo; /* texenv buffer colour; unit 1 uv map; noise offset */
    uint8_t use5, no_uni;     /* PM5-2: program 5 batch (the caller wrote its pm5 uniforms); no_uni: nd_emit writes no palette or uvso block */
    const float (*pal)[16];   /* palette entries, pcomp each, C3D_Mtx memory order */
    const NdPm5* p5;          /* PM5-3: the pm5 block of a model range (use5 from nd_model_state), else NULL */
    NdUnit u[3];              /* texture units 0, 1 and 2 (unit 2: the noise texture, FB-2); unit 0 ends the 64-byte header */
    uint32_t tev_col[6];      /* the colour word of each TEV stage that a colour source sets (the template holds 0 there), ABGR */
    uint32_t buf_col;         /* texenv buffer colour (register 0xFD), written when has_buf */
    float uvso[4], cmul[4], cadd[4], zmix[2]; /* game order x y z w, the words go out in memory order w z y x */
    float uvx[4];             /* SGEN-2: the unit 1 uv map (pm_gpu_set_tex1), game order; written at loc_uvx when has_uvx */
    float nzo[4];             /* FB-2: the noise offset uniform (game order: 120/64, 200/64, offset x, offset y), written at loc_nzo when has_nzo */
    const float (*pal_k)[16]; /* INTERPB2: the key frame twin of pal (same entry count), or NULL when K = L; read only while nd_kp_on */
    const float (*nrm_k)[4];  /* INTERPB2: the key frame twin of p5->nrm (3 rows x, y, z, 0), or NULL when K = L */
} NdDraw;
_Static_assert(offsetof(NdDraw, u) + sizeof(NdUnit) <= 64, "PERF2: the NdDraw hot header (to unit 0) fits 64 bytes");
#define ND_NPAL 21
typedef struct NdShadow {
    /* PERF2 step 3: what every draw reads first (template id, valid bits, units, colours, the uniform block), the template words, then the palette copies */
    int tmpl;                 /* -1 = unknown */
    uint32_t pal_valid;       /* bit k: palette entry k holds pal[k] */
    uint8_t u_on[3], cfg_valid, uni_valid, uvx_valid, nzo_valid, col_valid, has_buf;
    uint32_t cfg;
    NdUnit u[3];
    uint32_t col[6], buf_col;
    float uni[16];
    float uvx[4];             /* SGEN-2 */
    float nzo[4];             /* FB-2 */
    uint32_t tmpl_val[64];    /* ND_TMPL_WORDS max, register values of the template last written (for word level deltas) */
    float pal[ND_NPAL][16];
    float pal_k[ND_NPAL][16]; /* INTERPB2: the K twin of the pal row last written (valid with pal_valid; kept only while nd_kp_on) */
} NdShadow;
/* INTERPB2: the patch list of the t = 0.5 (L) frame. While nd_kp_on, a float uniform write of a matrix-derived value adds a patch: the word position in
 * the command buffer and the K words. base is the first word of the data command ([param0][header][param1..]); first is the index of the first of the 4
 * floats among the command parameters (parameter j sits at base[0] for j 0, else base[1 + j]). */
typedef struct NdKPatch { uint32_t* base; uint32_t first; float k[4]; } NdKPatch;
extern int nd_kp_on;
extern NdKPatch* nd_kp; extern unsigned nd_kp_n, nd_kp_cap, nd_kp_lost;
static inline void nd_kp_vec(uint32_t* base, unsigned first, const float* k) {
    if (nd_kp_n < nd_kp_cap) { NdKPatch* p = &nd_kp[nd_kp_n++]; p->base = base; p->first = first; p->k[0] = k[0]; p->k[1] = k[1]; p->k[2] = k[2]; p->k[3] = k[3]; }
    else nd_kp_lost++;
}
/* L1C0A: hits with draws in the open run; the cut (pm_gpu.c) */
extern unsigned pm_mq_run; void pm_mq_cut_do(unsigned r);
/* L1C0A: r 0 stream command, 1 range end, 2 miss, 3 post range, 4 texture load, 5 template rebuild, 6 viewport or projection */
static inline void pm_mq_cut(unsigned r) { if (__builtin_expect(pm_mq_run != 0u, 0)) pm_mq_cut_do(r); }
void nd_shadow_reset(NdShadow* s);
unsigned nd_emit_draw(uint32_t* out, NdShadow* sh, const NdDraw* d); /* returns the number of words written (even) */


/* NDTMPL (S1-3): render state and TEV template per key. The key holds the inputs of flush_draw's state setters and of the TEV builder.
 * Construct it with memset 0 and set the fields; the struct has no padding. pass: 0 main draw, 1 decal pass A, 2 decal pass B, 3 zmark pass 2.
 * The words are what C3Di_UpdateContext writes for the draw (register id, value). Colour words that depend on the PRIM, ENV or plan colours
 * hold 0 in the template (the per-draw uniform block patches them): a stage colour that no colour source sets holds 0xFFFFFFFF. */
typedef struct NdTmplKey {
    uint8_t pass, raw, cull;                          /* raw: graw batch; cull: GPU_CULLMODE (0 when not raw) */
    uint8_t z, zmark, zcmp, zupd, nocol, decal;       /* flush_draw flags */
    uint8_t atest_on, aref;                           /* alpha test: on and ref */
    uint8_t combine, tex, tex1, i8_0, i8_1, rgb_scale, r_mix, draw_3d, rect_2d, dview; /* TevKey fields of pm_gpu.c */
    uint8_t off_active, off_i8, r_memblend, r_replace, r_blend, noise;
    uint8_t two, t1only;                              /* combine 8: pm_comb_build inputs (with w0, w1) */
    uint8_t dblend, pad[2];                           /* KAMEK2: nd_dblend_of (dither alpha compare and blend) */
    uint32_t dbias;                                   /* decal bias, float bits (used when decal is set) */
    uint32_t w0, w1;                                  /* combine 8: the combiner words */
} NdTmplKey;
_Static_assert(sizeof(NdTmplKey) == 44, "NdTmplKey has no padding");
typedef struct NdTmplWord { uint16_t reg; uint32_t val; } NdTmplWord;
#define ND_TMPL_WORDS 64
/* the most words nd_emit_draw writes for one draw: the template (2 words a register), 2 texture units, 21 palette entries (20 words each), the uniforms, the draw tail. nd_emit_test proves it. */
#define ND_EMIT_MAX 768
#define ND_DECAL_BIAS 0.0000008f /* decal depth map offset, window depth units (13 steps of the 24-bit buffer): 0.4 world unit at eye z 2000, 0.00004 at z 20 (SEAM3, nd_decal_test.c) */
#define ND_DECAL_EPS 0.0000008f /* decal pass A depth map offset, same size */

/* returns the template id (0..255) of a key, building it on a miss; -1 when the table is full or the combiner words are refused */
int nd_tmpl_build(const NdTmplKey* k);
/* FB-2: the table is an LRU. A miss on a full table evicts the least recently used entry (not one built or hit since nd_tmpl_pin, so a model record keeps its ids).
 * nd_tmpl_gen counts evictions: an id then names another key, so a shadow of the ids is stale. nd_tmpl_pin marks the start of a batch of builds. */
void nd_tmpl_pin(void);
unsigned nd_tmpl_gen(void);
void nd_tmpl_touch(int id); /* PERF1-4c: a use of id without a build (the LRU clock as a build hit; the caller saw no eviction since its build) */
unsigned nd_tmpl_hi(void);       /* the most entries in use (log) */
unsigned nd_tmpl_misses(void);   /* KAMEKLAG: the builds of a new key since start (a repeat of the same inputs adds 0) */
/* the register writes of template id; returns the count (ND_TMPL_WORDS max) */
unsigned nd_tmpl_words(int id, const NdTmplWord** out);

/* Render state rules of the walker (the former pm_gbi.c nd_rnd_sync): other mode words to the draw flags. depth_img: the colour image is the z buffer image (a model drawn into
 * it is a depth write). set_memb 0: the memory blend flag is not changed by this state. atest -1 = off. */
typedef struct NdRender { uint8_t zcmp, zupd, blend, decal, nocol, memb, set_memb, depth; int16_t atest; uint8_t dblend; } NdRender; /* dblend: nd_dblend_of (KAMEK2) */
/* KAMEK2: dither alpha compare (G_AC_DITHER) and blend on the other mode L word m (inline: the snapshot units link without nd_tmpl.c) */
static inline int nd_dblend_of(uint32_t m) {
#ifdef ND_SEED_NO_DBLEND /* seeded fault of 3ds/tools/nd_kamek3_test.c */
    (void)m; return 0;
#endif
    const int blend = ((m & (3u << 20)) == (1u << 20) && (m & (3u << 16)) == 0) || ((m & (3u << 22)) == (1u << 22) && (m & (3u << 18)) == 0);
    return (m & 3u) == 3u && blend;
}
typedef struct NdMode { uint8_t ok; uint32_t om_h, om_l; uint32_t wh, wl; NdRender r; uint8_t has_cb, has_tx; uint32_t cw0, cw1, tw1, gand, gor; uint32_t bad; uint8_t has_g; } NdMode;
/* B9: has_cb: the list sets the combine (cw0, cw1 = the last G_SETCOMBINE); has_tx: the list sets TEXTURE (tw1 = its w1: s << 16 | t, the walker tss); gand, gor: the geometry ops composed (geom = (geom & gand) | gor); bad: the op code of the first other op (ok 0) */ /* B8: om_h, om_l = the list bits, wh, wl = the bits it writes; r = the list alone (nd_model_state merges) */
int nd_aux_state(const uint32_t* aw, unsigned n, NdMode* ax); /* S3L-3: the R13 words (n NdW2 pairs after the record) as a pre-list NdMode: SETOTHERMODE, SETCOMBINE, TEXTURE only, no geometry. 0: another op (fallback) */
int nd_mode_compile(NdMode* m, const unsigned* w);
void nd_render_state(uint32_t omode_h, uint32_t omode_l, int depth_img, NdRender* o);
int nd_edge_aa(uint32_t m); /* KMR11W: the N64 texture edge blender (AA_EN, IM_RD, CVG_X_ALPHA, ALPHA_CVG_SEL, not FORCE_BL, cycle 2 M=CLR_MEM B=A_MEM, not decal) */

/* TEV stage builder, shared by the template and by pm_gpu.c flush_tev_rebuild. st[i] holds the 5 words of C3D_TexEnv stage i
 * (source, operand, combiner, colour, scale), all 6 stages (unused = C3D_TexEnvInit words). n = stages in use. */
typedef struct NdTevIn {
    const NdTmplKey* k;           /* TEV fields of the key */
    const PmPlan* plan;           /* combine 8 */
    uint32_t prim, cconst, mixcol; /* 0xRRGGBBAA, 0 for a template */
} NdTevIn;
typedef struct NdTevOut {
    uint32_t st[6][5];
    uint32_t buf_color;           /* texenv buffer colour (ABGR), used when buf_set */
    int n, memb, buf_set;
    int mix_st;                   /* MERLEE: the stage of the V06 colour mix (its colour word is the mix colour), -1 none */
} NdTevOut;
void nd_tev_build(const NdTevIn* in, NdTevOut* out);
static inline uint32_t nd_abgr(uint32_t c) { return ((c & 255u) << 24) | (((c >> 8) & 255u) << 16) | (((c >> 16) & 255u) << 8) | (c >> 24); }

/* S3N-3a: the state of one model record (G_PM_REC, 14 pairs of words, R0 to R13) as a native draw. Pure: the record words and NdMCtx only, no walker global.
 * The caller fills NdMCtx from the tables and from the values the record does not carry (the sticky walker flags, the texture unit, the gv params). Returns 1 when
 * the record draws natively (d and st written), 0 for a fallback (lit, custom gfx, aux words, a refused combiner, another render mode, no combine entry). */
/* S3N-3d: the unit 0 words of block id at draw time, read from its slot (the walker's residency step). 0: the slot no longer holds it (fallback). */
int nd_tex_unit(int id, NdUnit* u);
/* S3N-6: nd_tex_unit with a slot hint (the slot and its generation, pm_tex.c pm_tex_slot_gen): a valid hint gives the words without the content search. hs < 0: none. */
int nd_tex_unit_hint(int id, int* hs, unsigned* hg, NdUnit* u);
int nd_tex_unit_fast(int id, int* hs, unsigned* hg, NdUnit* u); int nd_tex_unit_slow(int id, int* hs, unsigned* hg, NdUnit* u); /* L1C0A: the 2 parts of nd_tex_unit_hint */
unsigned pm_tex_slot_gen(int i); /* S3N-6 (pm_tex.c): the generation of a slot */
typedef struct NdMCtx {
    int zmark; float zn;       /* S5-2 (a): walker r_zmark (the zmark pass: pass 1 model depth and stencil mark, pass 2 constant depth zn * w) and its depth zn */
    int aux_ok;                /* S3L-3: the R13 words are decoded into this context (nd_aux_state, base_oh, comb, tss); 0 with R13 words: fallback */
    const NdMode* mode;        /* compiled render mode list of the record (R0 bits 16 to 23) */
    const NdUnit* u0;          /* texture unit 0 of the draw (nd_tex_get + nd_tex_block), NULL: no texture */
    int i8_0;                  /* unit 0 raster is I8 */
    const NdGvP* gv;           /* uvso, cmul, cadd, zmix of the draw (nd_gv_params) */
    int nrm_ok; float nrm5[3][4]; /* PM5-3: the walker normal rows at the draw (pal_ntab of the model's matrix); nrm_ok 0: a lit or fogged range refuses (why 4) */
    int has_comb; uint32_t comb_w0, comb_w1; /* R4 combine entry (words of the G_SETCOMBINE the record points to) */
    int tex_w, tex_h;          /* S3N-3c: the texture size of unit 0 (pot of the desc w, h, at least 8): the uv scale of the gv params */
    uint32_t tss;              /* S3N-3c: the TEXTURE scale word of the gv params (the list TEXTURE or the walker tss); gv is made per range */
    uint32_t geom_at;          /* S3N-3c: geometry mode of the draw (after the list ops and the group ops of its batch) */
    int geom_at_set;           /* S3N-3c: geom_at is used, else (geom_base & gand) | gor. Cull and z come from this geometry */
    int draw_3d, dview, rgb_scale, r_mix, r_memblend, r_replace; /* sticky walker flags */
    uint32_t prim, env, cconst, mixcol; /* used when the record does not set PRIM (R3 bit 2) */
    uint32_t prim_lod;         /* S3N-3d: nd_txw.prim_lod (G_SETPRIMCOLOR w0 low 16 bits; prim_lo8 is the low byte) */
    uint32_t dbias;            /* decal bias, float bits */
    uint32_t base_oh, base_ol, known_h, known_l; /* B8: the native other mode state (nd_c0) and the bits it has a value for */
    uint32_t geom_base;        /* B9: the geometry mode before the list (nd_txw.geom) */
    /* MDL-1b: tile 1 of an R13 record (the walker's live state after rec_aux and pm_gbi_bind_tile1): unit 1, its i8 flag, the uv map, the plan t1only */
    NdUnit* u1; int i8_1; int t1_valid; int t1only; float uvx[4]; unsigned loc_uvx;
    int wind;                  /* walker: the sign of the matrix determinant (gv_wind, until the matrix is native in 3c): cull sense */
} NdMCtx;
typedef struct NdMState { NdTmplKey k; NdTevOut to; int tmpl; int why; NdPm5 p5; /* PERF2: the pm5 block d->p5 points at (use5) */ } NdMState; /* why: fallback code 1 mode or combine entry, 2 aux words, 3 custom gfx, 4 lit or fog, 5 combiner refused, 6 tex1 or noise, 7 template full, 8 combine needs tile 1, the box product or a key value */
int nd_model_state(const uint32_t* rec, const NdMCtx* c, NdDraw* d, NdMState* st); /* 1 native, 0 fallback, -1 nost (B8: a read other mode bit has no value) */
int nd_model_state_spr(const uint32_t* rec, const NdMCtx* c, NdDraw* d, NdMState* st); /* PERF1-5: nd_model_state for the sprite context (pm_gpu_spr_build) through a 16-entry memo */
/* S3N-3c: the static ranges of a shape list (the former pm_gbi.c pm_dlc_native_ranges): index pool pointer, index count, geometry mode of the batch. */
typedef struct NdRng { const uint16_t* sd; unsigned nidx; uint32_t geom; } NdRng;
int pm_dlc_native_ranges(const void* list, uint32_t entry, NdRng* out, unsigned max, uint32_t oml, uint32_t omh); /* -1 the walker would not replay the list statically, -2 out full */
extern uint64_t pm_dlc_vm; extern int pm_dlc_vm_ok; /* PERF1-4b: the groups in view of the last pm_dlc_native_ranges (bit k: group k); ok when it returned >= 0 for 64 groups or fewer */
int pm_dlc_vis_mask(const void* list, uint64_t* out, uint32_t oml, uint32_t omh); /* NC0R: the record's other mode words */
int pm_dlc_geom_keep(const void* list, uint32_t* keep); /* MAPX-2: the entry geometry bits the groups of the list keep; -1 when the list is not built */ /* PERF1-4b: the groups of the list in view now (box test only); -1 when the list has no built static entry */
/* S3N-3c: a model record as native draws. c: the record state (geom_at is set per range). list: the geometry list (R12). emit 0: build only (ndmcheck);
 * emit 1: flush, then submit each draw (S3N-4). Returns the draw count, -1 fallback (nd_nat_why), -2 nost. Draws are read with nd_model_native. */
#define ND_NAT_MAX 64
typedef struct NdNat { NdDraw d; NdMState s; float pal[16], pal_k[16]; /* INTERPB2: pal_k the K twin of pal */ const uint16_t* sd; unsigned nidx; uint8_t zp; float zn; NdTmplKey tk; /* FB-2: the key of d.tmpl: a cache hit builds the id again (the LRU may have taken it over) */ } NdNat; /* S5-2: zp 1 = zmark pass 2, pal row 2 := zn * row 3. The draws of the record in progress (nd_model_draw); the cache keeps NdNatC */
/* PERF2 step 3: a cached draw of the native model cache (the pool of an NdMEnt): the draw, its index range, the zmark pass 2 factor, the MERLEE mix stage and
 * the template key. No palette (the hit points d.pal at its palette 0 of this view) and no NdMState (only the mix stage is read); the pm5 block is in a side pool. */
typedef struct __attribute__((aligned(64))) NdNatC {
    const uint16_t* sd; unsigned nidx; float zn; uint8_t zp; int8_t mix_st; /* HC9C: the hit head (first 64 bytes) */
    NdDraw __attribute__((aligned(64))) d; /* its own 64-byte hot header (PERF2 step 3) on the next line */
    NdTmplKey tk; } NdNatC; /* HC9C: the hit fields first, tk only for a template rebuild */
_Static_assert(offsetof(NdNatC, d) == 64, "HC9C: the hit head is one 64-byte line");
extern int nd_nat_why;
extern unsigned nd_nat_sub; /* MDL-5 census: sub-case of why 6 (1 a noise, 2 b tex1 no unit 1, 3 c aux off-screen, 4 d pm5 tex1), 0 other whys */
void nd_mdlfb_note(uint32_t prod, unsigned sub); /* MDL-5 census: one why 6 fallback of record prod (its address) */
int nd_model_draw(const uint32_t* rec, const NdMCtx* c, const void* list, int emit);
const NdNat* nd_model_native(unsigned j);
/* S3N-6: the native model cache. The key: the 14 record words (R0 to R13) and the walker state the draw reads before the record is applied (pm_gpu.c
 * pm_gpu_model_key). One entry per key: the combined matrix the ranges were cut with (the former pm_gbi.c combined), the unit 0 slot hint, and the draws (nd_mc_nat, n of them).
 * Open hash, 1024 entries, no division. Full table (3/4) or a full draw pool: clear all (counted by nd_mc_clears). */
/* the bits nd_render_state reads: om_h cycle type (bits 20, 21); om_l bits 0, 1, 3, 4, 5, 6, 10 to 14, 16 to 23, 28 to 31 (KMR11W: 3, 6, 13, 14 for nd_edge_aa). MAPX-2: cycle type is the only
 * other mode H field a native model draw reads (nd_model_state, the combine decision); the texture filter and TLUT are in the texture entry (nd_tex_get). */
#define ND_OMH_READ 0x00300000u
#define ND_OML_READ 0xF0FF7C7Bu
#define NDMC_RW 28
#define NDMC_SW 64
#define NDMC_KC 8
typedef struct NdMKey { uint32_t w[NDMC_RW + NDMC_SW]; uint32_t kc[NDMC_KC]; uint32_t h; uint32_t rp; } NdMKey; /* HC6 step 2: kc = key A (the record words, hashed on core 1: nd_mkey_a) and key B (walker other mode, geometry, handle and dlc generations): the compared words; w = the full key (a miss, the diagnostics) */ /* S3N-7: h = hash of w (nd_mc_hash), rp = the record address (not compared) */
#define ND_RAW_MAX 16
typedef struct __attribute__((aligned(32))) NdMEnt { uint32_t h, rp; uint64_t vmask; uint16_t off, n; uint8_t used, tex, why; uint32_t geom; int hs; unsigned hg; uint32_t tgen, ep, mver, uf; unsigned h1g; int16_t h1s; uint16_t ww, wh; } NdMEnt; /* WATER: ww, wh the tile 0 window the draws were built with (0: the full handle desc), the hit takes the same desc. MAPX-2: mver 0, or for an entry with a lit or fogged draw (use5: the pm5 block comes from the matrix) the matrix version of the record | 0x10000, which a hit needs again; uf the frame of the last lookup or store (mc_trim). TIK19: h1s, h1g the unit 1 slot of the draws and its generation (-1: no unit 1; the hit reads the unit 1 words again). PERF2 step 3: 64 bytes, the probe reads h and used in the first line; the key words are in a side array (nd_mc_keyw) */ /* vmask: the groups in view the draws were cut from (PERF1-4b: the hit compares the groups in view now; the key holds the state the cut reads); tgen: nd_tmpl_gen at the last template build of the draws (PERF1-4c) */
_Static_assert(sizeof(NdMEnt) == 64, "PERF2: NdMEnt is one 64 byte record (TIK19 h1s and h1g in its tail)");
unsigned nd_handle_gen(void);                                   /* bumped by each texture handle write (nd_tex_handle_set) */
NdMEnt* nd_mc_find(const NdMKey* k);                           /* the entry of key k (k->h set), NULL when none */
NdMEnt* nd_mc_find_rec(NdMKey* k);                             /* PERF1-4a: rec_run's lookup: the record address memo first, else sets k->h and probes */
unsigned nd_mc_xdiag(const NdMKey* k); /* MAPX-2 switch xferdiag: the first key word that differs from the closest stored entry of the same model (92: none) */
NdMEnt* nd_mc_store(const NdMKey* k, int tex, int hs, unsigned hg); /* the draws and group mask of the last nd_model_draw (it returned >= 0); NULL when more than ND_RAW_MAX ranges or no mask */
NdNatC* nd_mc_nat(NdMEnt* e, unsigned j);                      /* draw j of an entry (j < e->n) */
const uint32_t* nd_mc_keyw(const NdMEnt* e);                   /* PERF2: the key words of an entry (NDMC_RW + NDMC_SW) */
uint32_t nd_mc_hash(const NdMKey* k);                          /* S3N-7: the hash of the key words, set in pm_gpu_model_key */
void nd_mc_miss(const NdMKey* k);                              /* S3N-7: the class of one miss (diagnostic counters) */
unsigned nd_mc_size(void);                                     /* S3N-7 diagnostic: table size */
const NdMEnt* nd_mc_ent(unsigned i);                           /* S3N-7 diagnostic: entry i */
void nd_mc_diag_take(unsigned o[15]);                          /* S3N-7: the miss classes of the window (0 new, 1 clr, 2 rec, 3 st, 4 hd, 5 gv, 6 same, 7 rcap, 8 ncap: stores refused), then reset them; table use */
unsigned nd_mc_clears(void);
/* PERF1: exclusive tick timers, one per producer class of the walk (pm_gpu.c). Sampled frames only (pm_ph_on). A region's ticks less the regions timed
 * inside it. rec: G_PM_REC (rec_run); ent: G_PM_ENT and ent_gdl; spr: the native sprite draw; dlc: nd_sg_try; sub: every native submit.
 * PROF2-5: pm_gpu.c keeps a 4-deep stack of u32 start ticks (pm_gpu_ndt_push) and the ticks of the inner regions, so a region's exclusive time is its
 * total less its children. NDT_B declares the flag v (a clean frame: one load of pm_ph_on, no call, no timer struct); NDT_E pops into class k.
 * NDT_BD is the walker form: the PH bit of the walker debug word (one register test). */
/* PERF2 step 6: kick = kick_split and cmd_split_forced (out of sub); raw = nd_raw_native less its submit; the op classes (one tick per change of op class in
 * the walk, outside the regions, nd_walk.c walk_cls): tex (texture image, tile and load ops), comb (combine, colours, other modes), geo (vertices, triangles,
 * geometry mode), mtx (matrix ops, move word and memory), rect (rectangles, fill, scissor, colour and depth images), list (list ops, syncs, records, other). */
enum { NDT_REC, NDT_ENT, NDT_SPR, NDT_DLC, NDT_SUB, NDT_KICK, NDT_RAW, NDT_TEX, NDT_COMB, NDT_GEO, NDT_MTX, NDT_RECT, NDT_LIST, NDT_SNAP, NDT_LSC, NDT_ALT, NDT_RMDL, NDT_RENT, NDT_RSPR, NDT_RNR, NDT_MKEY, NDT_MMTX, NDT_MHIT,
    NDT_GENT, NDT_GMDL, NDT_GPLY, NDT_GNPC, NDT_GWRK, NDT_GFX, NDT_GTASK, NDT_GTHUD, NDT_GUI, NDT_GSUB, NDT_GHUD, NDT_GMODE, NDT_GWIN, NDT_RXF, /* GD0B */ /* PROF3: core 1 draw classes (cam_main.c, main_loop.c) */
    NDT_SUPD, NDT_SEMIT, /* DO3: C3Di_UpdateContext and nd_emit_draw inside the native submit */
    NDT_N }; /* NAT8A */
void pm_gpu_ndt_cls(int k); /* PERF2: an op of class k (NDT_TEX..NDT_LIST) in a timed walk; -1 ends the class span (the end of an outer list) */
unsigned nd_ent_cfull_all(void); unsigned nd_gdl_lists(void); /* PERF2: nd_ent.c totals */
void pm_gpu_updr_take(unsigned o[8]); /* DO3: since the last take: the reasons c3d_upd_needed returned 1 (flag word, light env, fixed attr, gas 7, unaligned, float uniform, int or bool uniform) */
void pm_gpu_cnt_take(unsigned o[8]); /* PERF2: since the last take: program switches, shadow resets, UpdateContext calls, splits, sprite memo hits, misses, full combine syncs in ent, ent_gdl lists */
void pm_gpu_ndt_push(void);
void pm_gpu_ndt_pop(int k);
void pm_gpu_ndt_take_g(uint64_t o[13], unsigned u[13], unsigned a[13]); /* GD0: the core 1 class ticks and nd_rec_nr calls of the window, then reset */
#define NDT_B(v) const int v = pm_ph_on; if (__builtin_expect(v, 0)) pm_gpu_ndt_push()
#define NDT_BD(v, dbg) const unsigned v = (dbg) & WD_PH; if (__builtin_expect(v, 0)) pm_gpu_ndt_push()
#define NDT_E(v, k) do { if (__builtin_expect((v) != 0, 0)) pm_gpu_ndt_pop(k); } while (0)
/* PROF2-5: the bits of pm_walk_dbg (pm_port.h): cen = phase census hooks (pm_ph_cen), fine = phasegbi op timers, ph = the class timers of
 * a sampled frame (pm_ph_on), orb = an orbdbg list is registered. */
enum { WD_CEN = 1u, WD_FINE = 2u, WD_PH = 8u, WD_ORB = 16u };
void pm_gpu_ndt_take(uint64_t o[NDT_N]); /* the ticks of the window, then reset (pm_phase.c prof report) */
void pm_gpu_ndt_take_e(uint64_t o[NDT_N][2], unsigned n[NDT_N]); /* L1PH0: the exclusive PMN0, PMN1 and the calls of each class, then reset */
unsigned pm_gbi_gvkey(uint32_t* o, unsigned max); /* S3N-6 (the former pm_gbi.c): the walker gv, tile, vp and plan state (pre-apply) */
void pm_gpu_model_key(const uint32_t* rec, NdMKey* k); /* S3N-6 (pm_gpu.c) */
void pm_gpu_model_keyb(const uint32_t* rec, NdMKey* k); /* HC6 step 2: kc only (key A from the payload, key B from the walker) */
uint32_t nd_mkey_a(const uint32_t* rec); /* HC6 step 2: key A of a record (core 1, nd_rec_model) */
/* HC6 step 3: the scalar walker state a miss leaves, as a change of the state before the record (nd_recs.c hit_delta): othermode H and L by mask and
 * value, geometry by AND and OR, the other fields when the record writes them (fl bits HD_*). Kept per cache entry (nd_mc_hd), made at its first hit. */
enum { HD_PRIM = 1, HD_ENV = 2, HD_FOG = 4, HD_BLEND = 8, HD_TEX = 16, HD_COMB = 32, HD_FOGF = 64, HD_OK = 128 };
typedef struct NdHitD { uint32_t omh_m, omh_v, oml_m, oml_v, kh, kl, g_and, g_or, prim, plod, env, fog, blend, tss, cw0, cw1; int16_t fm, fo; uint8_t fl, tex; } NdHitD;
NdHitD* nd_mc_hd(const NdMEnt* e); /* HC6 step 3: the state change of entry e (fl 0: not made yet) */
/* S3N-3d: the combine choice of one draw (the former pm_gbi.c nd_comb_dec). In: the combine words, the walker flags and the 16 combiner fields of tst1 (comb_a..d, comb_aa..ad,
 * comb2_a..d, comb2_aa..ad). Out: leg (legacy mode, or 8 with plan), use and plan (general plan), cc (constant colour of mode 4), and the walker state (mode5, pat, why, cyc, dual). */
typedef struct NdCombIn {
    uint32_t w0, w1, omode_h, prim, env, prim_lo8, key_c, key_s, conv_k4;
    uint32_t tst[16];
    int leg_mode, tex_on, use_t1, t1_valid, dual_on, box_prod, box_pat, box_folded, comb_set, comb_alpha_shade;
    int dblend; /* KAMEK2: nd_dblend_of of the other mode L word */
} NdCombIn;
typedef struct NdCombOut {
    int leg, mode5, pat, use, why, cyc, dual, plan_on, cc_on, env_on;
    uint32_t cc;
    PmPlan plan;
    int dblend; /* KAMEK2: the input dblend of the decision (the plan key) */
} NdCombOut;
void nd_comb_dec(const NdCombIn* in, NdCombOut* out);
/* NPSO2 (nd_decide.c, no walker global): the combine decision on explicit inputs; plan not coloured. mode5_prev: the value kept when leg 4 returns first. */
void nd_comb_core(const NdCombIn* in, unsigned vprim, int mode5_prev, NdCombOut* out);
unsigned nd_dec_misses(void); /* KAMEKLAG: decisions built since start (a repeat of the same inputs adds 0) */
/* NDR0D (nd_decide.c): nd_comb_core on core 1 with its own decision table and K4 (nd_snap.c). */
void nd_comb_core1(const NdCombIn* in, unsigned vprim, int mode5_prev, NdCombOut* out);
int nd_const_rgb(const NdCombIn* c, unsigned* out);
void nd_comb_tst(uint32_t w0, uint32_t w1, int use_t1, int box_folded, uint32_t t[16]);
void nd_comb_apply(const NdCombOut* o, uint32_t w0, uint32_t w1, int use_t1, uint32_t env); /* NDR0E1: the GPU part of sync_combine_work */
/* NPSO2: the decided pipeline of one NdPsoDesc (nd_decide.c). Colours are draw values: the plan has no constants, the TEV words no colour (nd_pso_colour). */
struct NdPsoOut { NdCombOut comb; NdRender rnd; NdTevOut tev; };
struct NdPsoDesc;
void nd_pso_build(const struct NdPsoDesc* d, struct NdPsoOut* o);
int nd_pso_cc(const struct NdPsoDesc* d, uint32_t prim, uint32_t env, uint32_t* cc);
void nd_pso_colour(const struct NdPsoOut* o, uint32_t prim, uint32_t env, uint32_t plod, uint32_t key, uint32_t keys, uint32_t cconst,
                   uint32_t tev_col[6], uint32_t* buf_col, uint32_t* vtx);
/* NPSO2D: one key of the pso lookup table (nd_pso_tab.c, from gen_pso_main.c): the inputs nd_comb_core reads except prim, env, leg_mode and box_pat.
 * flags: nd_pso_flags of the one-bit inputs; plod, vprim, conv_k4 as bytes; si: the index of the key's NdPsoSmall (the key index). */
typedef struct NdPsoKey {
    uint32_t cw0, cw1, omh, key_c, key_s;
    uint8_t conv_k4, plod, vprim, flags;
    uint16_t si;
} NdPsoKey;
/* NPSO2D: a plan of the table: its fields, and si[i], the index of its stage i in nd_pso_stage_raw (PmTevStage bytes, index 0 all zero). */
typedef struct NdPlanRec {
    int n;
    unsigned buf, vtx;
    unsigned char bufname, vtxname, uses_tex, uses_sha, uses_tex1, uses_noise;
    unsigned char ks[4][5], fold[6];
    uint8_t si[6];
} NdPlanRec;
/* NPSO2D: the small part of a key's NdCombOut: the plan is nd_pso_plan[pi] when plan_on (else no plan). */
typedef struct NdPsoSmall {
    uint32_t cc;
    int8_t leg, mode5, pat, use, why, cyc, dual, plan_on, cc_on, env_on;
    uint8_t pi, pad;
} NdPsoSmall;
uint8_t nd_pso_flags(int tex_on, int use_t1, int t1_valid, int dual_on, int box_prod, int box_folded, int comb_set, int comb_alpha_shade);
int nd_pso_in_eq(const NdPsoKey* d, const NdCombIn* w, unsigned vprim); /* NPSO2D: w equals key d in every input of nd_comb_core but prim, env, leg_mode, box_pat */
void nd_pso_fix(NdCombOut* o, const NdCombIn* w, int mode5_prev); /* NPSO2D: a table decision under w's colours, box_pat and mode5 */
int nd_pso_find(const NdCombIn* w, unsigned vprim, NdCombOut* o); /* nd_psolk.c: 1 and the table comb of the key equal to w in o; 0 when none */
int nd_pso_find_i(const NdCombIn* w, unsigned vprim, NdCombOut* o); /* NDR0A (nd_psolk.c): the key index of the hit, -1 when none */

/* S6-2c-1: an entity list cut at its state ops (segment compile, row S6-2c). A segment is the geometry ops [op0, op1) (VTX, TRI1, TRI2; its triangles are
 * tri0 to tri0 + ntri - 1 in list order) and the state ops [sop0, op0) that come before it, decoded into d (the delta, the nd_mode_compile rules).
 * tex is the tile 0 texture state at op0 (nd_dlc_tex_decode of the list prefix). Sync ops are neutral. A geometry op after a state op starts a segment.
 * Any op outside the known set refuses the list: NDR_OP and *bad = the op code. Slots are tracked over the whole list (the walker keeps them). */
typedef struct NdEntDelta {
    uint32_t wh, wl, vh, vl;    /* SETOTHERMODE_H/L of the delta: written bits and their values */
    uint32_t gand, gor;         /* GEOMETRYMODE ops composed: (geom & gand) | gor */
    uint32_t cw0, cw1;          /* SETCOMBINE (last of the delta) */
    uint32_t prim, prim_lod, env; /* SETPRIMCOLOR, SETENVCOLOR (last of the delta) */
    uint32_t tw0, tw1;          /* TEXTURE (last of the delta) */
    uint8_t has_mode, has_geom, has_comb, has_prim, has_env, has_tex;
    uint8_t n_tex;              /* texture state ops in the delta: SETTIMG, SETTILE, SETTILESIZE, LOADBLOCK, LOADTLUT, LOADTILE */
} NdEntDelta;
typedef struct NdEntSeg {
    NdEntDelta d;
    NdTexDec tex;
    uint32_t sop0, op0, op1;
    uint32_t tri0, ntri;
} NdEntSeg;
#define ND_ENT_MAXSEG 512u
int nd_ent_segments(const uint32_t* l, NdEntSeg* seg, unsigned maxseg, unsigned* nseg, uint32_t* bad);
/* S6-2c-2: the geometry ops (VTX, TRI1, TRI2) of an entity list copied into out (word pairs, G_ENDDL last): the list the static compile takes. Returns the op count of l (the index of its G_ENDDL). */
unsigned nd_ent_strip(const uint32_t* l, uint32_t* out);

/* The walker entry points (were pm_gbi.h, S10-1): nd_walk.c, nd_cen.c and nd_mtx_set.c define them. */
void pm_gbi_init(void);
void pm_gbi_fallback(void);
/* Once a frame. The log gets one summed line per second, and only when it changes. */
void pm_gbi_end_frame(void);
const char* pm_gbi_stats(void);

#endif
