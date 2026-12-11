#ifndef PM_GPU_H
#define PM_GPU_H

void pm_gpu_init(void);
void pm_gpu_begin(int clear);
void pm_gpu_begin_wait(void); /* LB1: the GPU part of a pending frame start; a no-op when none is pending */
void pm_gpu_end(void);
/* The HUD rows at the top of the bottom screen. The log scrolls underneath.
 * line0: fps row. stats: stats row, NULL = off. mem: memory and VRAM rows. pos: Mario row, NULL = off. map: the 3 row map block (rows 4 to 6). */
void pm_gpu_hud(const char* line0, const char* stats, char (*mem)[40], const char* pos, char (*map)[40]);
int pm_gpu_drew(void);
void pm_gpu_read_frame(unsigned short* dst);
int pm_gpu_depth_at(int x, int y, unsigned* d24); /* F03 */

/* Row-vector F3DEX matrix: out = v * m. The shader multiplies object-space
 * vertices by this, then the viewport and the screen tilt. */
void pm_gpu_set_mvp(const float m[4][4], float vp_sx, float vp_sy, float vp_tx, float vp_ty);
void pm_gpu_set_mode(int zbuffer, int lighting);
int pm_gpu_mode_is(int zbuffer, int lighting); /* R2B */
/* PO3b: the raw Vtx path (switch gpuvtx, off by default) */
int pm_gpu_gvtx_load(const void* vtx, unsigned n);
int pm_gpu_gv_room(unsigned n);
/* GV5: lighting, texgen and fog of a raw batch (shader pm5). lflag x = lighting, y = texgen, z = fog. */
typedef struct { float lflag[4], amb[4], col[7][4], dir[7][4], lk0[4], lk1[4], fogu[4]; } PmFx;
int pm_gpu_gv_zcoef(float* a, float* b);
void pm_gpu_set_ntab(const float (*ntab)[3][4]); /* the normal rows of the game matrices of the gm table */
int pm_gpu_gv5_ok(void);
int pm_gpu_gstat_alloc(unsigned n, unsigned char** out); /* DLC2 */
void pm_gpu_gstat_commit(unsigned first, unsigned n);
void pm_gpu_gstat_reset(void);
unsigned pm_gpu_gstat_used(void);
int pm_gpu_grange(const float (*tab)[4][4], unsigned gm, const float vp[4], const float uvso[4], const float cmul[4], const float cadd[4], const float zmix[2], int ct, const PmFx* fx, const unsigned short* idx, unsigned nidx); /* 0 fail, 1 new batch, 2 extended */
int pm_gpu_gidx_room(unsigned n);
const unsigned char* pm_gpu_gring(void);
unsigned pm_gpu_flush_gen(void);
int pm_gpu_gappend(unsigned i0, unsigned i1, unsigned i2, unsigned g0, unsigned g1, unsigned g2);
int pm_gpu_gtrip(const float (*tab)[4][4], const unsigned g[3], const float vp[4], const float uvso[4], const float cmul[4], const float cadd[4], const float zmix[2], int ct, const PmFx* fx, const unsigned ri[3], unsigned ro[3], unsigned* mv); /* mv (may be NULL): bit i = ro[i] is an edge copy (TRI-2) */
void pm_gpu_gv_reset(void);
void pm_gpu_gv_stats(unsigned o[4]);
void pm_gpu_note_mvp(const float m[4][4], float sx, float sy, float tx, float ty);
void pm_gpu_set_rgb_scale(int scale); /* 1 or 2, texture stage only */
void pm_gpu_set_combine(int mode); /* 0 shade, 1 primitive, 2 texture * shade */

/* S25: a general RDP combiner as PICA texenv stages (mode 8). The stages are built by pm_comb.c. */
enum { PM_S_TEX0, PM_S_VTX, PM_S_CONST, PM_S_PREV, PM_S_BUF, PM_S_TEX1, PM_S_TEX2 }; /* PT07: TEX2 is the noise texture of the RDP NOISE input */
enum { PM_O_C, PM_O_1MC, PM_O_A, PM_O_1MA };
enum { PM_F_REPLACE, PM_F_MODULATE, PM_F_ADD, PM_F_SUBTRACT, PM_F_INTERP, PM_F_MULADD, PM_F_ADDSIGNED };
enum { PM_NM_NONE, PM_NM_ZERO, PM_NM_PRIM, PM_NM_ENV, PM_NM_PLOD, PM_NM_SHADE, PM_NM_PK, PM_NM_KEYC, PM_NM_KEYS, PM_NM_HALF, PM_NM_K4, PM_NM_FC, PM_NM_FKP, PM_NM_FKN, PM_NM_KH, PM_NM_X0, PM_NM_X1, PM_NM_X2, PM_NM_X3 }; /* PK: PRIM - CENTER, B6 */
typedef struct {
    unsigned char src[3], op[3], func; /* one channel group of one stage */
    unsigned char scale; /* 0 or 1: x1, 2 or 4: the PICA stage scale (result x scale, then clamp) */
} PmTevCh;
typedef struct {
    PmTevCh g[2];       /* 0 colour, 1 alpha */
    unsigned char cname; /* what the stage constant holds (PM_NM_*) */
    unsigned constant;  /* RGBA 0xRRGGBBAA, from cname */
} PmTevStage;
typedef struct {
    int n;               /* stages in use, 1 to 6 */
    PmTevStage st[6];
    unsigned char bufname, vtxname; /* PM_NM_*: the buffer colour, and what the vertex colour carries */
    unsigned buf, vtx;   /* RGBA, from the names */
    unsigned char uses_tex, uses_sha, uses_tex1, uses_noise; /* a stage reads TEXTURE0, the vertex alpha as shade alpha, TEXTURE1, TEXTURE2 (noise) */
    unsigned char ks[4][5]; /* FX2a, FX3c: derived constants PM_NM_X0..X3, see x_colour in pm_comb.c */
    unsigned char fold[6]; /* H06b3: B, C, D of the folded form (TN_* and alpha flag), see pm_comb.c; fold[2] is 0 when unused */
} PmPlan;
void pm_gpu_set_plan(const PmPlan* p);
void pm_gpu_render_src(unsigned omode_h, unsigned omode_l, int depth_img); /* S1-3: the inputs of the render flags just set (ndref oracle only) */
void pm_gpu_plan_key(unsigned w0, unsigned w1, int two, int t1only); /* S1-3: call before pm_gpu_set_plan: the pm_comb_build inputs of that plan */
/* Plan with TEXTURE1: its coordinates are uv * (sx, sy) + (ox, oy). The caller has made the unit 1 texture (pm_tex_set_aux). */
void pm_gpu_set_tex1(float sx, float sy, float ox, float oy);

/* pm_comb.c. Build the stages of one G_SETCOMBINE (two cycles when `two`). t1only: TEXEL1 is the bound texture.
 * Returns 0 and fills `out`, or a reason: 1 more than 6 stages, 2 (unused), 3 COMBINED read after a
 * sub-stage, 4 more constants than the PICA has, 5 no vertex or texture source for a name. */
int pm_comb_build(unsigned w0, unsigned w1, int two, int t1only, PmPlan* out);
int pm_comb_build_v(unsigned w0, unsigned w1, int two, int t1only, int vprim, PmPlan* out); /* NDR0D: vprim as an argument, build statics locked */
void pm_comb_swap_c2(unsigned s[8]);
void pm_comb_set_k4(unsigned k4); /* G_SETCONVERT K4, 0..255: the combiner input K4 */
/* Fill the constants. prim, env RGBA 0xRRGGBBAA, plod 0..255 (PRIM_LOD_FRAC), key and keys RGBA 0xRRGGBB00 (CENTER, SCALE). */
void pm_comb_colours(PmPlan* p, unsigned prim, unsigned env, unsigned plod, unsigned key, unsigned keys);
void pm_comb_colours_k(PmPlan* p, unsigned prim, unsigned env, unsigned plod, unsigned key, unsigned keys, unsigned k4); /* NDR0D: K4 as an argument */
/* What the stages give, as the PICA computes them. t0, shade: RGBA 0..1. out: RGBA 0..1. */
void pm_comb_eval(const PmPlan* p, const float t0[4], const float t1[4], const float shade[4], float out[4]);
void pm_gpu_set_const(unsigned rgba); /* combine mode 4: flat colour (a = factor on texture alpha) */
/* NDR0E1: the GPU state for the snapchk compare (pm_gpu.c) */
int pm_gpu_comb_now(void); const PmPlan* pm_gpu_plan_now(void); unsigned pm_gpu_const_now(void); unsigned pm_gpu_env_now(void);
void pm_gpu_set_zmark(int on, float zn); /* B3b: case 6 model: depth test against the world, constant depth write */
void pm_gpu_set_nocolor(int on); /* S25: the blender returns the frame buffer colour, so only depth is written */
void pm_gpu_set_render(int zcmp, int zupd, int blend, int atest, int decal);
void pm_gpu_dbg_mode(unsigned m); /* FX1-2b: L othermode word for the orbdbg log */
void pm_gpu_set_prim(unsigned rgba, unsigned lod); /* SPR4-prim: lod = the prim LOD word (low 16 bits of G_SETPRIMCOLOR w0) */
/* V06: a last stage mixes the colour to rgb of `rgba` by its alpha (the RDP blender with the blend or fog colour and the fog alpha). */
void pm_gpu_set_mix(int on, unsigned rgba);
void pm_gpu_set_memblend(int on); /* FX2a: blender B is the memory alpha */
void pm_gpu_set_env(unsigned rgba); /* combine mode 5: lerp from ENV (vertex colour) to PRIM by texel */
/* Draw the current batch now. The next vertices belong to a different texture. */
void pm_gpu_flush(void);
void pm_gpu_flush_at(int line);
void pm_gpu_dcsum_frame(unsigned frame); /* DS0: per drawn frame; prints the dcsum line every 300 frames */
void pm_gpu_gbiprof_report(unsigned frames);
/* N64 pixels, y down. Clipped to the 320x240 picture inside the 400-wide target. */
void pm_gpu_set_scissor(int x0, int y0, int x1, int y1);
const int* pm_gpu_sci_raw(void); /* NC0S: the raw words of the last scissor unit (gsci_r) */

/* V05: draws go to an off-screen RGBA image for the colour image at base (width stride pixels) until pm_gpu_off_end. */
int pm_gpu_side_pass(void (*draw)(void)); /* FLAMEGPU: a pass outside the replay records */
void pm_gpu_side_split(void); /* FLAMESPLIT: a command list split inside the draw of a side pass (frame list only) */
#include <stdint.h>
extern uint32_t* pm_gpu_side_cmd; /* FLAMELIN: the linear list buffer of the next pass (NULL: the frame list); fault fix: uint32_t for u32 */
extern uint32_t pm_gpu_side_cmd_words;
int pm_gpu_off_begin(const void* base, int stride, int siz, int band_h); /* siz: 3 = 32 bit, 2 = 16 bit, 1 = 8 bit. band_h: 0 whole slot cleared, else only the band of the rows 0..band_h */
void pm_gpu_off_end(void);
int pm_gpu_off_count(void); /* B1: off-screen slots started this frame */
/* B2: T2 grab. Copies the full width of the frame being drawn (rows y0..y1-1 are the window: the copy is reused when texrects drew only other rows) into the upright slot (cfb, siz 2).
 * Returns 0 = no slot, 1 = slot reused, 2 = new copy (the command list was split). */
int pm_gpu_grab(const void* cfb, int y0, int y1);
int pm_gpu_grab_prev(const void* prev_cfb); /* PT12 */
void pm_gpu_set_replace(int on); /* off-screen fill: write the pixel, no blend */
void pm_gpu_fill_rect(int x0, int y0, int x1, int y1, unsigned rgba);
void pm_gpu_fill_depth(int x0, int y0, int x1, int y1, float d); /* B3: depth write only, d 0 near .. 1 far */
void pm_gpu_tex_rect_z(int x0, int y0, int x1, int y1, float s0, float t0, float s1, float t1, float d); /* B3: tests depth d */
void pm_gpu_fill_rect_z(int x0, int y0, int x1, int y1, unsigned rgba, float d); /* X01: tests depth d (0 near .. 1 far) */
void pm_gpu_tex_rect(int x0, int y0, int x1, int y1,
                     float s0, float t0, float s1, float t1);
extern float pm_f255[256], pm_f127[256]; /* PG3 O11: i / 255.f and (signed char)i / 127.f for a byte i */

#endif

/* GV1g: the defaults of the full GPU path. 1 = on unless the switch nogv1 / noraw1 is set. 0 = off unless the switch gv1 / raw1 is set. */
#define PM_GV1_DEFAULT 1
#define PM_RAW1_DEFAULT 1
/* HUDGM: game matrices per task (nd_mtx_set.c gm_tab); the rectangle palette slot is PM_GM_N */
#define PM_GM_N 1024u
/* DLC: compiled replay of the map shape display lists. 1 = on unless the switch nodlc is set. 0 = off unless the switch dlc is set. */
