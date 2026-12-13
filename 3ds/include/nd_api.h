/* nd_api.h: the native draw API skeleton (NATIVEAPI, plan_nativeapi.md S0).
 * One NDC_NAPI command per draw: word 1 = the core 0 runner (a function pointer), payload = its input record. stream_run (nd_rec.c)
 * calls the runner, so a new producer never edits nd_rec.c. Pso table: nd_pso_n64 gives an id per distinct N64 state description;
 * an entry never changes after its id is returned. Recorded on core 1, executed on core 0.
 */
#ifndef ND_API_H
#define ND_API_H
#include <stdint.h>

typedef void (*NdNapiRun)(const uint32_t* rec); /* core 0: draw one recorded command; rec = the payload, 8-byte aligned */
void nd_rec_napi(NdNapiRun run, const void* rec, unsigned units); /* nd_rec.c, core 1: rec holds units 8-byte units, 1 to 255 */
void nd_rec_napi_s(NdNapiRun run, const void* rec, unsigned units); /* nd_rec.c, core 1, NDR3: as nd_rec_napi; the runner takes the armed snap */
void nd_snap_mesh(void); /* nd_snap.c, core 1: the snap of the next draw (NDR3: also before a glyph record) */
void nd_rec_xf(NdNapiRun run, const uint32_t* rec); /* NDR5, nd_rec.c, core 1: one transform record taken as a state op */
void nd_rec_st(NdNapiRun run, const void* rec, unsigned units); /* NDR0E2, nd_rec.c, core 1: a snap record taken as a state op */
void nd_vtx_run(const uint32_t* rec); void nd_tri1_run(const uint32_t* rec); void nd_tri2_run(const uint32_t* rec); void nd_mtx_run(const uint32_t* rec); void nd_pop_run(const uint32_t* rec); void nd_mvm_run(const uint32_t* rec); void nd_call_run(const uint32_t* rec); void nd_txr_run(const uint32_t* rec); void nd_frect_run(const uint32_t* rec); void nd_lst_run(const uint32_t* rec); void nd_mnd_run(const uint32_t* rec); void nd_mvx_run(const uint32_t* rec); void nd_cimg_run(const uint32_t* rec); void nd_nop_run(const uint32_t* rec); void nd_rtex_run(const uint32_t* rec); /* NAT6G1, nd_walk.c, core 0 */
void nd_txs_run(const uint32_t* r); void nd_oml_run(const uint32_t* r); void nd_prim_run(const uint32_t* r); /* NAT6A, nd_walk.c, core 0: stream state records */
void nd_epm_run(const uint32_t* r); void nd_cbd_run(const uint32_t* r); /* NAT6C, nd_walk.c, core 0: the stream mark, a combine unit of a custom gfx range */

typedef uint16_t NdPso;
#define ND_PSO_MAX 256u

/* N64 state description: combine words (cw0, cw1, with the 0xfc byte), othermode L render mode value of gDPSetRenderMode,
 * othermode H bits the draw sets and their mask. */
typedef struct NdPsoN64 { uint32_t cw0, cw1, oml, omh, omh_m; } NdPsoN64;
NdPso nd_pso_n64(const NdPsoN64* d); /* core 1 */
const NdPsoN64* nd_pso_get(NdPso id); /* core 0 */

/* NPSO1 (plan_endgame.md v3 section 2): the complete static pipeline state of a draw. gen_pso_tab (NPSO3) decides each
 * description once at build time. A call site states it with ND_PSO_DESC. Colours (prim, env) are draw values, not state. */
typedef struct NdPsoDesc {
    uint32_t cw0, cw1;   /* combine words with the 0xFC byte (G_SETCOMBINE w0, w1) */
    uint32_t omh, oml;   /* other mode H and L, full words */
    uint32_t geom;       /* geometry mode word */
    uint32_t key_c, key_s, conv_k4; /* G_SETKEYR/GB words, G_SETCONVERT k4 */
    uint8_t tex_on, use_t1, t1_valid, dual_on; /* texture on, combine uses tile 1, tile 1 loaded, two-cycle dual texture */
    uint8_t box_prod, box_folded, comb_set, comb_alpha_shade; /* draw_box window product state, combine set, alpha shade */
    uint8_t leg_prev, vprim, zimg, plod; /* mode of the previous decision, pm_comb_vprim, colour image is the z image, prim LOD byte */
} NdPsoDesc;
#define ND_PSO_DESC(name, ...) static const NdPsoDesc name = { __VA_ARGS__ } /* NPSO1: the scan of gen_pso_tab finds this name */
typedef struct NdPsoOut NdPsoOut;  /* NPSO2: the decided TEV, blend and render blocks of one description */
const NdPsoOut* nd_pso(NdPso id);  /* NPSO3: core 0, the table entry of a description id */

/* NATIVEAPI S4 (particles): one NDC_NAPI record for a run of effect draws, one instance per nd_parts_add. Each instance is m units of the
 * stream form (8 bytes each): pre state units, the ND_FS_CALL unit of its static flat list (a triangle list with one vertex load at slot 0),
 * post units. Core 1 writes the instances into the stream (NAT5E); core 0 runs the pre units with the walker, draws the list natively (nd_part_draw) and runs the post units. */
typedef struct NdParts { unsigned n, pre, m, ok; const void* list; uint32_t u[2u + 2u * 252u]; } NdParts;
void nd_parts_begin(NdParts* b, unsigned pre, unsigned post); /* core 1 */
void nd_parts_add(NdParts* b, const uint32_t* units);        /* core 1: units = m units (2 words each) */
void nd_parts_end(NdParts* b);                               /* core 1: records the open run (no-op when empty) */
void nd_pbeg_run(const uint32_t* r); void nd_pdraw_run(const uint32_t* r); void nd_pend_run(const uint32_t* r); /* NAT5E, nd_walk.c, core 0 */
void nd_rec_nat(NdNapiRun run, uint32_t a, uint32_t b); void nd_snap_vprim(unsigned v); /* NAT5E, core 1 */
struct NdNDev;
int nd_part_draw(const struct NdNDev* t);                    /* nd_geom.c, core 0: one flat particle list from its v2 entry units (DEL5B1); 0 = not drawn (run its units) */

/* NATIVEAPI A1 (NAPI2B): the shared direct-draw helpers. A direct executor (core 0) states a draw without the walker's op stream: the pso gives the
 * combine decision (made once, cold), the texture comes from a descriptor, the rectangle from the N64 rectangle words.
 * NdBindDesc: one texture window as a bind needs it (the facts nd_tile_bind_slow reads from nd_txw.td[n] and tst1). wrap: cms, cmt, masks, maskt (the
 * G_SETTILE words); sz: the SetTileSize window (10.2); x0, y0: the window origin in texels; stride in texels of the format. */
typedef struct NdBindDesc {
    const void* src; const void* pal;
    int pal_n; unsigned fmt, siz;
    int stride, x0, y0, w, h;
    unsigned wrap[4];
    int sz[4];
} NdBindDesc;
int nd_tex_bind_desc(const NdBindDesc* d, int n); /* nd_tex_set.c, core 0: bind d to tile n; 1 when the texture layer already held it */
/* COINTEX2: nd_warm.c, texture warm of the item entity frames */
void nd_warm_note_src(const void* src); /* item_entity_load: a raster of an item script (world cache), its binds are recorded */
void nd_warm_record(const NdBindDesc* d); /* nd_tex_bind_desc load arm */
void nd_warm_reset(void); /* the world HUD cache buffer is rebuilt: the records point into it */
void nd_warm_begin(void); /* battle end: start a replay pass */
void nd_warm_step(int per); /* logic thread, once a step: replay up to per records on the walker */
int nd_warm_count(void);
int nd_warm_pending(void);
void nd_warm_replay(int from, int n);
int nd_tex_win_desc(NdBindDesc* o, const void* timg, int timg_stride, unsigned fmt, unsigned siz, const unsigned wrap[4], int ldx, int ldy, int ldw, int ldh,
                    int uls, int ult, int lrs, int lrt, const void* pal, int pal_n); /* nd_tex_set.c: tile 0 after a gDPLoadTextureTile (tex_win0); 0 = not valid */

int nd_direct_ready_w(void);                   /* FSLAG: as nd_direct_ready, and 1 also for a window image (nd_tgt_win): the contents of a rotating window draw direct. The hud, glyph and texture rectangle executors use it; every other direct executor keeps nd_direct_ready */
int nd_direct_ready(void);                     /* core 0: 1 when the walker state lets a direct rectangle draw (main colour image, no shaded sprite, no off-screen tile 1); else -1 role, -2 colour image, -3 shaded sprite, -4 tile 1 target */
int nd_direct_bind(NdPso id, uint32_t prim, uint32_t env); /* core 0: the state of pso id for the next rectangles; 0 = not stated (nothing changed, run the old path) */
int nd_direct_tex(const NdBindDesc* d);        /* core 0: tile 0 = d; the walker's nd_tsz_set bookkeeping and the bind */
void nd_direct_rect(uint32_t w0, uint32_t w1, uint32_t hs, uint32_t hd); /* core 0: one texture rectangle of tile 0 (the G_TEXRECT words, 1 or 2 cycle) */
void nd_direct_end(void);                      /* core 0: the walker rebinds and resyncs at its next draw */
void nd_direct_fallback(unsigned why);        /* core 0, cold: a record the direct executor handed back to the old path (census line napihud) */
void nd_direct_m1_clear(void);           /* core 0: S5CHUDB try 3, clears the shaded sprite raster flag (m1.valid) before a direct IA8 draw */
int nd_glyph_can(int texW);                    /* NAPI3B, core 0: 1 when a message glyph of this raster width can be drawn by nd_glyph_draw under the walker state (checked before any state is touched) */
void nd_glyph_draw(uint32_t raster, uint32_t pal, int tlut, int w, int h, int ulx, int uly, int lrx, int lry, int s, int t, int dsdx, int dtdy); /* core 0: the glyph texture state (nd_tex_bind_glyph) and its rectangle */
void nd_tex_bind_glyph(uint32_t raster, uint32_t pal, int tlut, int w, int h); /* nd_tex_set.c, core 0: the palette and block load and tile size ops of a glyph, run as setters */
uint32_t nd_direct_prim(void);                 /* core 0: the walker's primitive colour */
uint32_t nd_direct_env(void);                  /* core 0: the walker's environment colour */

/* NATIVEAPI E5b (S5PQUAD): one fill rectangle with its primitive colour (S1FILL's record, plus the kind). x0..x1, y0..y1: the lower right is
 * exclusive. rgba: 0xRRGGBBAA. kind: 0 overlay translucent, 1 overlay opaque (CVG_DST_SAVE), 2 quad opaque (PM_CC_PRIM_FULL_ALPHA), 3 quad
 * translucent. nd_fill_run (nd_direct.c, core 0) states the combine and render mode of the kind and fills. */
typedef struct { int32_t x0, y0, x1, y1; uint32_t rgba, kind; } NdFillRec;
void nd_fill_run(const uint32_t* u); /* nd_direct.c, core 0: the NDC_NAPI runner of an NdFillRec */
void nd_fill_rec(const NdFillRec* f); /* nd_direct.c, core 1, NDR2A: a fill record: its pso snap, the record run and the feed of nd_ds */
void nd_dir_rec(NdNapiRun run, const void* rec, unsigned units, const NdPsoN64* pd, uint32_t prim); /* nd_direct.c, core 1, NDR2A: a direct record with its pso snap */
void nd_rec_alt(NdNapiRun run, const void* rec, unsigned units, int s, const uint32_t* au, unsigned an, int lost); /* nd_rec.c, core 1, NAT5R: a record and its fallback units as an alt range */
uint32_t* nd_alt_open(void); void nd_alt_close(uint32_t* br, uint32_t* ab); extern unsigned char nd_alt_raw_on; /* NAT5F, nd_rec.c and nd_ds.c, core 1 */
void nd_alt_eput(uint32_t w0, uint32_t w1); void nd_alt_et_begin(void); uint32_t* nd_alt_et_end(uint32_t end); /* NAT5A, nd_rec.c, core 1 */
uint32_t* nd_alt_call(uint32_t w0, uint32_t w1); void nd_alt_call_end(uint32_t* blk); /* NAT5N */
struct NdDs; void nd_rec_ew(const struct NdDs* s); void nd_ew_run(const uint32_t* r); /* NC0B: the entry record of a static call */
#define ND_C6_MARK ND_FS_W0(ND_FS_MISC, ND_FS_MISC_EP << 16) /* NAT6B */
void nd_cpy_run(const uint32_t* rec); void nd_alt_mark(unsigned rc); /* NAT6B: copy state records (nd_walk.c, core 0), the slot patch (nd_rec.c, core 1) */
struct NdDs; struct NdDs* nd_alt_scr_on(void); void nd_alt_scr_off(void); void nd_rec_alt_raw(NdNapiRun run, const void* rec, unsigned units, int s, const uint32_t* au, unsigned an); void nd_alt_run_x(const uint32_t* ab); /* NAT5T */
void nd_alt_run(const uint32_t* ab); /* nd_rec.c, core 0, NAT5R: the alt range [ab[0], ab[1]) of a record (a spare unit) */
void nd_dir_rec_alt(NdNapiRun run, const void* rec, unsigned units, const NdPsoN64* pd, uint32_t prim, const uint32_t* au, unsigned an); /* nd_direct.c, NAT5R */
void nd_dir_rec_raw(NdNapiRun run, const void* rec, unsigned units, const NdPsoN64* pd, uint32_t prim, const uint32_t* au, unsigned an); /* NAT5T */
uint32_t nd_dir_prim1(void); /* nd_direct.c, core 1, NDR2A: nd_direct_prim at record time (game files do not include nd_ds.h) */
void nd_dir_drop(void); /* nd_direct.c, core 0, NDR2A: a fallback walk never takes the pso snap */

/* S5TRECT: one texture window load plus one texture rectangle (the rect words as gbi.h writes them). 13 units (104 bytes on 32-bit: 2 pointers,
 * 23 words, fill and pad). nd_trect_run (nd_direct.c, core 0) is the NDC_NAPI runner. */
typedef struct NdTRect {
    const void* img; const void* pal; uint32_t pal_n, fmt, siz, width, height;
    int32_t uls, ult, lrs, lrt; uint32_t cms, cmt, masks, maskt;
    uint32_t w0, w1, hs, hd;
    uint32_t cw0, cw1, oml, omh, prim, fill, pad; /* pad bit 0: keep the walker's prim (nd_direct_prim) instead of prim */
} NdTRect;
_Static_assert(sizeof(NdTRect) % 8 == 0 && sizeof(NdTRect) == 104, "NdTRect: 13 whole 8-byte units");
void nd_trect_run(const uint32_t* u);
void nd_trect_rec(const NdTRect* r); /* nd_direct.c, core 1, NDR2B: pso snap, record (nd_rec_napi_s) and feed of one texture rectangle */
void nd_ds_feed(const uint32_t* u, unsigned n); /* nd_rec.c, core 1 (NST2E) */
void nd_ds_feed_dir(const uint32_t* u, unsigned n); /* nd_rec.c, NST2J: nd_ds_feed for a direct draw (sc_lost 1) */
void nd_lsc_begin(void); void nd_lsc_begin_v(unsigned vprim); /* NREC4 */ void nd_lsc_end_at(uint32_t* dst); /* NREC2 */ uint32_t* nd_rec_last_pay(void); void* nd_rec_data_st(unsigned bytes); /* NCONV1D1, nd_rec.c, nd_snap.c */

/* GD9A (nd_ublk.c): the status bar block census. Core 1 brackets the block (nd_ublk_begin, nd_ublk_end); core 0 runs the records
 * (nd_ublk_run) and the prof line takes the window counts (nd_ublk_take). nd_ub_on is the bracket flag (nd_rec.c). */
void nd_ublk_begin(unsigned site); void nd_ublk_end(void); void nd_ublk_run(const uint32_t* rec);
void nd_ublk_take(unsigned o[11], unsigned long long* tk); void nd_ublk_unit(uint32_t w0, uint32_t w1);
void nd_ublk_napi(NdNapiRun run, const void* rec, unsigned units); extern int nd_ub_on;

#endif

/* S5CHUDA (NATIVEAPI E1): one transformed textured quad of a complex HUD element, between nd_direct_bind/nd_direct_tex and nd_direct_end. nd_direct_quad
 * runs the matrix push-load of mtx (the old gSPMatrix w1), the load of the 4 Vtx at vtx4 to slots 0 to 3, the triangles (0,1,2) and (0,2,3) and the pop,
 * each by the walker function of the op; the first triangle does not rebind tile 0 (nd_dq_on). nd_tex_blk_desc: the descriptor of tile 0 after
 * gDPLoadTextureBlock of an image w x h (wrap = cms, cmt, masks, maskt); 0 = not valid (a mask, a block over 2048 texels, or the window call refuses). */
void nd_direct_quad(uint32_t mtx, const void* vtx4);
int nd_tex_blk_desc(NdBindDesc* o, const void* timg, unsigned fmt, unsigned siz, int w, int h, const unsigned wrap[4], const void* pal, int pal_n);
