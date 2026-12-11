/* FLAMEGPU: the flame mask D_800B32E0 on the GPU. Two 32 x 64 RGBA8 render targets take turns: a step reads the last mask as a vertex array,
 * computes each texel in the vertex shader (3ds/shaders/flame.v.pica) and draws it into the other target, which the flame draws sample. One
 * pass of 2 draws per game step, in a command list of its own that no replay record holds (pm_gpu_side_pass): the right eye and the 60 FPS
 * key copy sample the same mask and do not run the step again. */
#include <3ds.h>
#include <citro3d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "nd_flame.h"
#include "pm_gpu.h"
#include "pm_linear.h"
#include "pm_port.h"
#include "pm_tex.h"
#include "pm_shader_flame_shbin.h"
#include "pm_hangdump.h"

extern void C3Di_UpdateContext(void);
extern unsigned char __C3D_Context[]; /* citro3d context: the dirty flags of the texture units (pm_gpu.c reads it the same way) */
void pm_gx_drain(void);
extern unsigned char D_800B32E0[];
extern unsigned char D_09000000_353BB0[], D_09000400_353FB0[]; /* each 32 x 64 I4: the 32 x 32 images 0000 + 0200 and 0400 + 0600 */

enum { U_NOISE = 0, U_SEL = NDFL_H, U_PW = U_SEL + 4, U_PHASE = U_PW + 4, U_N = U_PHASE + 1 };
enum { OFFT_FLAME = 9 }; /* the entry of the off-screen image list of pm_tex.c that no slot of pm_gpu.c uses */
enum { PAD_BYTES = 256 }; /* KPAB: pad after each attribute 0 buffer */

static C3D_Tex mask_tex[2];
static C3D_RenderTarget* mask_rt[2];
static DVLB_s* dvlb;
static shaderProgram_s prog;
static NdFlameVtx* vmain;
static NdFlameVtx* vrow0;
static uint16_t* idx;
static uint8_t* mask_lin; /* FCRAM copy of the mask of the step (GX_TextureCopy in step_draw): the attribute 0 buffer, not VRAM */
static C3D_FVec unif[U_N];
static int u_base = -1, cur, built, live, fresh = 1;
static unsigned step_phase;

void pm_flame_gpu_init(void) {
    for (int i = 0; i < 2; i++) {
        if (!C3D_TexInitVRAM(&mask_tex[i], NDFL_W, NDFL_H, GPU_RGBA8)) { pm_log_e("flame: no VRAM for the mask"); return; }
        C3D_TexSetFilter(&mask_tex[i], GPU_LINEAR, GPU_NEAREST);
        C3D_TexSetWrap(&mask_tex[i], GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
        mask_rt[i] = C3D_RenderTargetCreateFromTex(&mask_tex[i], GPU_TEXFACE_2D, 0, -1);
        if (!mask_rt[i]) { pm_log_e("flame: mask render target failed"); return; }
    }
    dvlb = DVLB_ParseFile((u32*)pm_shader_flame_shbin, pm_shader_flame_shbin_size);
    if (!dvlb) { pm_log_e("flame: shader failed"); return; }
    shaderProgramInit(&prog);
    shaderProgramSetVsh(&prog, &dvlb->DVLE[0]);
    const int n = shaderInstanceGetUniformLocation(prog.vertexShader, "noise");
    const int s = shaderInstanceGetUniformLocation(prog.vertexShader, "sel");
    const int p = shaderInstanceGetUniformLocation(prog.vertexShader, "pw");
    const int h = shaderInstanceGetUniformLocation(prog.vertexShader, "phase");
    /* KPAB: the uniform block must end inside the 96 vertex float registers (the upload writes U_N vec4 from u_base) */
    if (n >= 2 && s == n + U_SEL && p == n + U_PW && h == n + U_PHASE && n + U_N <= 96) u_base = n;
    else pm_log_e("flame: uniform layout %d %d %d %d, %d registers, limit 96", n, s, p, h, U_N);
}

static int build(void) {
    if (u_base < 0) return 0;
    /* KPAB: 16-byte aligned (the GPU reads these addresses); the attribute buffers get 256 bytes of pad (the vertex loader may read a burst past the last byte) */
    vmain = pm_linear_memalign((NDFL_VMAIN + NDFL_VROW0) * sizeof *vmain, 16);
    idx = pm_linear_memalign((NDFL_IMAIN + NDFL_IROW0) * sizeof *idx, 16);
    mask_lin = pm_linear_memalign(NDFL_PIX * 4 + PAD_BYTES, 16);
    if (!vmain || !idx || !mask_lin) { pm_log_e("flame: no linear memory for the mesh"); pm_linear_free(vmain); pm_linear_free(idx); pm_linear_free(mask_lin); vmain = NULL; idx = NULL; mask_lin = NULL; return 0; }
    vrow0 = vmain + NDFL_VMAIN;
    nd_flame_mesh(D_09000400_353FB0, vmain, vrow0, idx);
    PM_FLUSH_NOTE(vmain, (NDFL_VMAIN + NDFL_VROW0) * sizeof *vmain);
    GSPGPU_FlushDataCache(vmain, (NDFL_VMAIN + NDFL_VROW0) * sizeof *vmain);
    PM_FLUSH_NOTE(idx, (NDFL_IMAIN + NDFL_IROW0) * sizeof *idx);
    GSPGPU_FlushDataCache(idx, (NDFL_IMAIN + NDFL_IROW0) * sizeof *idx);
    float rows[NDFL_H][4];
    nd_flame_noise_pack(D_09000000_353BB0, rows);
    for (int r = 0; r < NDFL_H; r++) unif[U_NOISE + r] = FVec4_New(rows[r][0], rows[r][1], rows[r][2], rows[r][3]);
    for (int i = 0; i < 4; i++) {
        unif[U_SEL + i] = FVec4_New(i == 0, i == 1, i == 2, i == 3);
        unif[U_PW + i] = FVec4_New(1.f / (float)(1 << (4 * i)), 0.f, 0.f, 0.f);
    }
    built = 1;
    return 1;
}

/* KPAB debug words. flame4: attribute 0 is a stride-4 copy of the mask (entry n = mask byte n, the other bytes 0), written by the CPU after
 * a GX copy wait; the shader and the values are unchanged. flamelin: the pass list goes to a linear FCRAM buffer, not the frame list.
 * With neither word the pass is as before (stride 1 copy in mask_lin, frame list). */
/* LIN_BYTES: one flame pass list. The measured lists were 0xf90 and 0x17a0 bytes (10032 in all). libctru GPUCMD_Add calls svcBreak
 * when a list passes its buffer end (a process abort, not a silent overwrite). 0x10000 is 6.5 times the measured size. A worst-case
 * count of the pass is OPEN. */
enum { LIN_BYTES = 0x10000 };
static uint8_t* mask_x4;
static uint8_t* lin_slot[4];
static unsigned lin_n;
static uint8_t* a0_ptr;
static unsigned a0_stride = 1;

static void mesh_bind(const NdFlameVtx* v) {
    C3D_BufInfo bi;
    BufInfo_Init(&bi);
    BufInfo_Add(&bi, a0_ptr, a0_stride, 1, 0x0); /* the mask copy in FCRAM (regs_put or flame4), stride 1 as before */
    BufInfo_Add(&bi, v, sizeof *v, 2, 0x21);
    C3D_SetBufInfo(&bi);
}

/* the fragment side of the pass as registers, not through citro3d: the state citro3d holds stays the one of the port and goes out again after */
static void regs_put(void) {
    static const u32 tev0[5] = { 0, 0, 0, 0, 0 }; /* replace with the vertex colour */
    static const u16 stage[6] = { GPUREG_TEXENV0_SOURCE, GPUREG_TEXENV1_SOURCE, GPUREG_TEXENV2_SOURCE, GPUREG_TEXENV3_SOURCE, GPUREG_TEXENV4_SOURCE, GPUREG_TEXENV5_SOURCE };
    for (int i = 0; i < 6; i++) GPUCMD_AddIncrementalWrites(stage[i], tev0, 5);
    GPUCMD_AddWrite(GPUREG_TEXENV_UPDATE_BUFFER, 0); /* no fog */
    GPUCMD_AddWrite(GPUREG_LIGHTING_ENABLE0, 0);
    GPUCMD_AddWrite(GPUREG_FACECULLING_CONFIG, 0);
    GPUCMD_AddWrite(GPUREG_FRAGOP_CLIP, 0);
    GPUCMD_AddWrite(GPUREG_SCISSORTEST_MODE, 0);
    GPUCMD_AddWrite(GPUREG_EARLYDEPTH_TEST1, 0);
    GPUCMD_AddWrite(GPUREG_EARLYDEPTH_TEST2, 0);
    GPUCMD_AddWrite(GPUREG_COLOR_OPERATION, 0x00E40100); /* blend unit */
    GPUCMD_AddWrite(GPUREG_BLEND_FUNC, 0x01010000);      /* source only */
    GPUCMD_AddWrite(GPUREG_FRAGOP_ALPHA_TEST, 0);
    GPUCMD_AddWrite(GPUREG_STENCIL_TEST, 0);
    GPUCMD_AddWrite(GPUREG_DEPTH_COLOR_MASK, 0x00000F00); /* no depth test, write R G B A */
    GPUCMD_AddWrite(GPUREG_COLORBUFFER_READ, 0xF);
    GPUCMD_AddWrite(GPUREG_COLORBUFFER_WRITE, 0xF);
    GPUCMD_AddWrite(GPUREG_DEPTHBUFFER_READ, 0);
    GPUCMD_AddWrite(GPUREG_DEPTHBUFFER_WRITE, 0);
    GPUCMD_AddMaskedWrite(GPUREG_TEXUNIT_CONFIG, 0xB, 0x00001000); /* no texture unit in the flame pass (the flame shader writes no texture coordinates) */
}

static void step_draw(void) {
    const int dst = cur ^ 1;
    if (fresh) { C3D_RenderTargetClear(mask_rt[cur], C3D_CLEAR_COLOR, 0, 0); fresh = 0; } /* the N64 buffer starts as zeros */
    GX_TextureCopy(mask_tex[cur].data, 0, (u32*)mask_lin, 0, NDFL_PIX * 4, 8); /* MECH: cast to the u32* of GX_TextureCopy (compile fault) */ /* the GPU copies the mask (VRAM) to FCRAM: the draws read it there, after the fill above */
    const C3D_AttrInfo sa = *C3D_GetAttrInfo();
    const C3D_BufInfo sb = *C3D_GetBufInfo();
    C3D_AttrInfo ai;
    AttrInfo_Init(&ai);
    AttrInfo_AddLoader(&ai, 0, GPU_UNSIGNED_BYTE, 1);
    AttrInfo_AddLoader(&ai, 1, GPU_UNSIGNED_BYTE, 4);
    AttrInfo_AddLoader(&ai, 2, GPU_UNSIGNED_BYTE, 4);
    C3D_FrameDrawOn(mask_rt[dst]);
    C3D_SetAttrInfo(&ai);
    mesh_bind(vmain);
    C3Di_UpdateContext();      /* all pending state goes out first, so the draws below write nothing over the pass */
    shaderProgramUse(&prog);   /* not C3D_BindProgram: the uniform copy of citro3d keeps the values of the port */
    regs_put();
    unif[U_PHASE] = FVec4_New((float)step_phase, 0.f, 0.f, 0.f);
    GPUCMD_AddWrite(GPUREG_VSH_FLOATUNIFORM_CONFIG, 0x80000000u | (u32)u_base);
    GPUCMD_AddWrites(GPUREG_VSH_FLOATUNIFORM_DATA, (const u32*)unif, U_N * 4);
    /* FLAMESPLIT (debug word): the pass list is cut after the state and after the first draw, so a stop shows the part that
     * stops the GPU (the watchdog names the last entry). Frame list only: with flamelin the word does nothing. */
    int split = PMDL("flamesplit");
    if (split && PMDL("flamelin")) {
        static int once_refused;
        if (!once_refused++) pm_log("flame: split needs the frame list");
        split = 0;
    }
    if (split) {
        static int once_on;
        if (!once_on++) pm_log("flame: split pass");
        pm_gpu_side_split();
    }
    C3D_DrawElements(GPU_TRIANGLES, NDFL_IMAIN, C3D_UNSIGNED_SHORT, idx);
    if (split) pm_gpu_side_split();
    mesh_bind(vrow0 - 4 * NDFL_ROW0);
    C3D_DrawElements(GPU_TRIANGLES, NDFL_IROW0, C3D_UNSIGNED_SHORT, idx + NDFL_IMAIN);
    /* the texture units 0 to 2 go out again: citro3d writes their enable bits (0x080) with the next update, so the pass list
     * ends with the texture state of the port (the native draws depend on it) */
    *(volatile unsigned*)(__C3D_Context + 32) |= 0x3800000u;
    C3Di_UpdateContext();
    C3D_SetAttrInfo((C3D_AttrInfo*)&sa);
    C3D_SetBufInfo((C3D_BufInfo*)&sb);
    cur = dst;
}

void pm_flame_gpu_frame(void) {
    if (live) pm_tex_set_offscreen(OFFT_FLAME, D_800B32E0, NDFL_W, &mask_tex[cur], 1, NDFL_W, NDFL_H);
}

/* the side pass with the KPAB words (flame4, flamelin): the attribute 0 buffer of the draws and the list buffer of the pass */
static int flame_pass(void) {
    if (PMDL("flame4")) {
        if (!mask_x4) {
            mask_x4 = pm_linear_memalign(NDFL_PIX * 16 + PAD_BYTES, 16);
            if (!mask_x4) { pm_log_e("flame4: no linear memory"); return 0; }
            memset(mask_x4, 0, NDFL_PIX * 16 + PAD_BYTES); /* only the entries 4n are written below: the others stay 0 */
        }
        pm_gpu_begin_wait();
        GX_TextureCopy(mask_tex[cur].data, 0, (u32*)mask_lin, 0, NDFL_PIX * 4, 8);
        pm_gx_drain(); /* the copy is in the GPU queue: the CPU reads it after the GPU has run it */
        for (unsigned n = 0; n < NDFL_PIX * 4; n++) mask_x4[4 * n] = fresh ? 0 : mask_lin[n]; /* fresh: the pass clears the target first */
        PM_FLUSH_NOTE(mask_x4, NDFL_PIX * 16 + PAD_BYTES);
        GSPGPU_FlushDataCache(mask_x4, NDFL_PIX * 16 + PAD_BYTES);
        a0_ptr = mask_x4;
        a0_stride = 4;
    } else {
        a0_ptr = mask_lin;
        a0_stride = 1;
    }
    if (PMDL("flamelin")) {
        if (!lin_slot[0])
            for (int i = 0; i < 4; i++) lin_slot[i] = pm_linear_memalign(LIN_BYTES, 16);
        if (lin_slot[0] && lin_slot[1] && lin_slot[2] && lin_slot[3]) {
            pm_gpu_side_cmd = (u32*)lin_slot[lin_n++ & 3u];
            pm_gpu_side_cmd_words = LIN_BYTES / 4;
        }
    }
    static int logged; /* KPAB: one line for the console log: which attribute stride and which list the first pass uses */
    if (!logged++) pm_log("flame: first pass, attr0 stride %u, list %s", a0_stride, pm_gpu_side_cmd ? "linear" : "frame");
    const int ok = pm_gpu_side_pass(step_draw);
    pm_gpu_side_cmd = NULL;
    return ok;
}

/* Switch flamevec (debug): once, before the first step, the GPU runs the 8 frames of 3ds/tests/flame/n64_isk03.bin (copied to the SD card as
 * flamevec.bin), each mask is read back and compared with the N64 bytes. Then 128 more steps (every noise scroll) are written to
 * flamegpu.bin after the seed mask, for the host model (nd_flame_test --gpu). Each read back waits for the GPU. */
static __attribute__((cold, noinline)) void vec_test(void) {
    enum { VEC = 4 + NDFL_PIX + 8 * (4 + 2 * NDFL_PIX) };
    uint8_t* v = malloc(VEC);
    u32* buf = pm_linear_alloc(NDFL_PIX * 4);
    FILE* f = fopen("sdmc:/3ds/PaperMario/flamevec.bin", "rb");
    FILE* o = fopen("sdmc:/3ds/PaperMario/flamegpu.bin", "wb");
    if (!v || !buf || !f || !o || fread(v, 1, VEC, f) != VEC) { pm_log_e("flamevec: no vector file or memory"); goto out; }
    for (unsigned y = 0; y < NDFL_H; y++)
        for (unsigned x = 0; x < NDFL_W; x++) buf[nd_flame_tile(x, y)] = 0x01010101u * v[4 + y * NDFL_W + x];
    PM_FLUSH_NOTE(buf, NDFL_PIX * 4);
    GSPGPU_FlushDataCache(buf, NDFL_PIX * 4);
    pm_gpu_begin_wait();
    GX_TextureCopy(buf, 0, mask_tex[cur].data, 0, NDFL_PIX * 4, 8);
    pm_gx_drain();
    fresh = 0;
    const uint8_t* p = v + 4 + NDFL_PIX;
    unsigned total = 0;
    for (int i = 0; i < 8 + 128; i++) {
        uint8_t img[NDFL_PIX];
        uint32_t ult = 0;
        if (i < 8) memcpy(&ult, p, 4);
        step_phase = i < 8 ? ult >> 2 : (unsigned)(i - 7);
        if (!flame_pass()) { pm_log_e("flamevec: no pass"); break; }
        GX_TextureCopy(mask_tex[cur].data, 0, buf, 0, NDFL_PIX * 4, 8);
        pm_gx_drain();
        GSPGPU_InvalidateDataCache(buf, NDFL_PIX * 4);
        unsigned mixed = 0;
        for (unsigned y = 0; y < NDFL_H; y++)
            for (unsigned x = 0; x < NDFL_W; x++) {
                const u32 w = buf[nd_flame_tile(x, y)];
                img[y * NDFL_W + x] = (uint8_t)w;
                mixed += w != 0x01010101u * (w & 255u);
            }
        if (i < 8) {
            unsigned bad = 0, first = 0;
            int dmax = 0;
            for (unsigned k = 0; k < NDFL_PIX; k++) {
                const int d = abs((int)img[k] - (int)p[4 + NDFL_PIX + k]);
                if (d && !bad++) first = k;
                if (d > dmax) dmax = d;
            }
            total += bad;
            pm_log("flamevec step %d phase %u: bytes differing %u of %u, max %d, first x %u y %u, mixed %u", i, step_phase, bad, NDFL_PIX, dmax,
                first % NDFL_W, first / NDFL_W, mixed);
            p += 4 + 2 * NDFL_PIX;
            if (i == 7) { pm_log("flamevec total: bytes differing %u of %u", total, 8 * NDFL_PIX); fwrite(img, 1, NDFL_PIX, o); }
        } else fwrite(img, 1, NDFL_PIX, o);
    }
    pm_log("flamevec done");
out:
    if (f) fclose(f);
    if (o) fclose(o);
    pm_linear_free(buf);
    free(v);
}

void pm_flame_gpu_step(unsigned phase) {
    if (!built && !build()) return;
    static int tested;
    if (PMDL("flamevec") && !tested++) vec_test();
    step_phase = phase & 127u; /* KPAB: the shader takes (y - phase) mod 128 in floats; the reduced phase gives the same rows and keeps the float exact */
    if (!flame_pass()) return;
    live = 1;
    pm_flame_gpu_frame();
}

#ifdef PM_DEVKIT
#include "ctrdk/dump.h"
/* HANGDUMP: the flame regions of the GPU hang dump (pm_hangdump.c): the mesh, the index and the mask buffers, the two mask
 * targets (VRAM) and the flame shader binary. */
void pm_flame_dump_regions(void) {
    if (vmain) ctrdk_dump_region("vmain", vmain, (NDFL_VMAIN + NDFL_VROW0) * sizeof *vmain);
    if (idx) ctrdk_dump_region("idx", idx, (NDFL_IMAIN + NDFL_IROW0) * sizeof *idx);
    if (mask_lin) ctrdk_dump_region("mask_lin", mask_lin, NDFL_PIX * 4 + PAD_BYTES);
    if (mask_x4) ctrdk_dump_note("mask_x4", mask_x4, NDFL_PIX * 16 + PAD_BYTES);
    ctrdk_dump_note("mask_tex0", mask_tex[0].data, NDFL_PIX * 4);
    ctrdk_dump_note("mask_tex1", mask_tex[1].data, NDFL_PIX * 4);
    ctrdk_dump_note("shader_flame", pm_shader_flame_shbin, pm_shader_flame_shbin_size);
}
#endif
