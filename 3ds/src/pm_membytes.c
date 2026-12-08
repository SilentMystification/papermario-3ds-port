/* Switch membytes (debug tool): bytes per frame for each buffer the CPU writes or the PICA reads. Azahar does not model memory timing,
 * so these counters, not the frame time, rank the buffers. CPU writes are counted at the producer (MB_ADD). PICA reads come from a walk
 * of the finished command words of the frame, so every draw path is seen: for each indexed draw the index bytes and 16 bytes per distinct
 * vertex (the post transform cache makes the true value this or a little more). Textures: each distinct address once per frame, whole
 * level 0 (an upper bound). One line per 120 drawn frames and at each change of game mode or map. */
#include <3ds.h>
#include <stdlib.h>
#include <string.h>
#include "pm_gpu_int.h"
#include "pm_membytes.h"
#include "pm_port.h"

int pm_mb_on;
unsigned pm_mb_b[MB_N];
void pm_route_mapid(int* area, int* map);
int pm_route_mode(void);

#define TEX_SEEN 256
static unsigned mb_reg[0x300];     /* PICA register shadow, kept across frames */
static unsigned* mb_stamp;         /* distinct vertex marks, one per u16 index */
static unsigned mb_draw;
static unsigned mb_tex[TEX_SEEN], mb_ntex;
static unsigned mb_last[MB_N];     /* PICA reads of the last L frame, repeated by a key frame */
static unsigned mb_nl, mb_nk, mb_peak_cmd, mb_peak_rv, mb_peak_ri;
static unsigned mb_frame_rv, mb_frame_ri, mb_prev_rv, mb_prev_ri;
static int mb_mode = -1, mb_area = -1, mb_map = -1;
static const unsigned short* mb_sidx;
static unsigned mb_nsidx;

static void mb_texture(unsigned u) {
    static const unsigned short dim[3] = { 0x082, 0x092, 0x09A }, addr[3] = { 0x085, 0x095, 0x09D }, type[3] = { 0x08E, 0x096, 0x09E };
    static const unsigned char bits[16] = { 32, 24, 16, 16, 16, 16, 16, 8, 8, 8, 4, 4, 4, 8, 0, 0 };
    const unsigned pa = mb_reg[addr[u]] << 3;
    for (unsigned i = 0; i < mb_ntex; i++) if (mb_tex[i] == pa) return;
    if (mb_ntex < TEX_SEEN) mb_tex[mb_ntex++] = pa;
    const unsigned d = mb_reg[dim[u]], n = (d >> 16 & 0x7FFu) * (d & 0x7FFu) * bits[mb_reg[type[u]] & 0xFu] / 8u;
    pm_mb_b[pa >= 0x20000000u || pa - 0x1F000000u < 0x200000u ? MB_R_TEXLIN : MB_R_TEXVRAM] += n;
}

static void mb_draw_elements(void) {
    const unsigned base = mb_reg[0x200] << 3, cfg = mb_reg[0x227], n = mb_reg[0x228];
    const unsigned ipa = base + (cfg & 0x0FFFFFFFu), vpa = base + mb_reg[0x203], stride = (mb_reg[0x205] >> 16) & 0xFFu;
    for (unsigned u = 0; u < 3; u++) if (mb_reg[0x080] >> u & 1u) mb_texture(u);
    const unsigned short* ix = NULL;
    int ik = MB_R_OTHER;
    for (int c = 0; c < nb.rchunk_n && !ix; c++) {
        const unsigned pa = (unsigned)osConvertVirtToPhys(nb.rchunk[c].idx);
        if (ipa - pa < GRING_IDX * 2u) { ix = nb.rchunk[c].idx + (ipa - pa) / 2u; ik = MB_R_RINGI; }
    }
    if (!ix && mb_sidx) {
        const unsigned pa = (unsigned)osConvertVirtToPhys(mb_sidx);
        if (ipa - pa < mb_nsidx * 2u) { ix = mb_sidx + (ipa - pa) / 2u; ik = MB_R_STATI; }
    }
    if (!ix || !(cfg >> 31)) { pm_mb_b[MB_R_OTHER] += n * ((cfg >> 31) + 1u); return; }
    pm_mb_b[ik] += n * 2u;
    int vc = -1;
    for (int c = 0; c < nb.rchunk_n && vc < 0; c++) if (vpa == (unsigned)osConvertVirtToPhys(nb.rchunk[c].vtx)) vc = c;
    mb_draw++;
    for (unsigned i = 0; i < n; i++) {
        const unsigned v = ix[i];
        if (mb_stamp[v] == mb_draw) continue;
        mb_stamp[v] = mb_draw;
        pm_mb_b[vc < 0 ? MB_R_OTHER : (vc == 0 && v >= GRING_VTX) ? MB_R_STATV : MB_R_RINGV] += stride;
    }
}

static void mb_write(unsigned reg, unsigned v, unsigned mask) {
    if (reg >= 0x300u) return;
    unsigned m = 0;
    for (unsigned b = 0; b < 4; b++) if (mask >> b & 1u) m |= 0xFFu << (8u * b);
    mb_reg[reg] = (mb_reg[reg] & ~m) | (v & m);
    if (reg == 0x22Fu && (v & m)) mb_draw_elements();
}

static void mb_walk(const unsigned* w, unsigned n) {
    for (unsigned i = 0; i + 1u < n;) {
        const unsigned h = w[i + 1u], reg = h & 0xFFFFu, mask = h >> 16 & 0xFu, extra = h >> 20 & 0xFFu;
        mb_write(reg, w[i], mask);
        for (unsigned k = 0; k < extra && i + 2u + k < n; k++) mb_write(h >> 31 ? reg + 1u + k : reg, w[i + 2u + k], mask);
        i += (2u + extra + 1u) & ~1u;
    }
}

static void mb_line(void) {
    if (!mb_nl && !mb_nk) return;
    /* the SD log cuts a long line, so the window is four short lines. mbw: ringv ringi statv stati cmd kc texup. mbr: ringv ringi statv
     * stati cmd kc texlin texvram other. mbp: the largest frame: ring vertex, ring index, command bytes. All are window sums in bytes. */
    const unsigned* b = pm_mb_b;
    pm_log_evt("membytes f%u mode %d map %d:%d L %u K %u chunks %d", pm_frame_count(), mb_mode, mb_area, mb_map, mb_nl, mb_nk, nb.rchunk_n);
    pm_log_evt("mbw %u %u %u %u %u %u %u", b[MB_W_RINGV], b[MB_W_RINGI], b[MB_W_STATV], b[MB_W_STATI], b[MB_W_CMD], b[MB_W_KC], b[MB_W_TEXUP]);
    pm_log_evt("mbr %u %u %u %u %u %u %u %u %u", b[MB_R_RINGV], b[MB_R_RINGI], b[MB_R_STATV], b[MB_R_STATI], b[MB_R_CMD], b[MB_R_KC], b[MB_R_TEXLIN], b[MB_R_TEXVRAM], b[MB_R_OTHER]);
    pm_log_evt("mbp %u %u %u", mb_peak_rv, mb_peak_ri, mb_peak_cmd);
    memset(pm_mb_b, 0, sizeof pm_mb_b);
    mb_nl = mb_nk = 0;
    mb_peak_cmd = mb_peak_rv = mb_peak_ri = 0;
}

static void mb_scene(void) {
    int a, m;
    const int mode = pm_route_mode();
    pm_route_mapid(&a, &m);
    if (mode != mb_mode || a != mb_area || m != mb_map || mb_nl >= 120u) mb_line();
    mb_mode = mode; mb_area = a; mb_map = m;
}

void pm_mb_frame(const unsigned* cb, unsigned words, const unsigned short* sidx, unsigned nsidx, unsigned kcw) {
    if (!mb_stamp) {
        mb_stamp = (unsigned*)calloc(65536u, sizeof *mb_stamp);
        if (!mb_stamp) return;
    }
    if (!pm_mb_on) { pm_mb_on = 1; mb_walk(cb, words); memset(pm_mb_b, 0, sizeof pm_mb_b); return; } /* the first frame only fills the register shadow */
    mb_scene();
    unsigned before[MB_N];
    memcpy(before, pm_mb_b, sizeof before);
    mb_sidx = sidx; mb_nsidx = nsidx; mb_ntex = 0;
    mb_walk(cb, words);
    pm_mb_b[MB_W_CMD] += words * 4u;
    pm_mb_b[MB_R_CMD] += words * 4u;
    pm_mb_b[MB_W_KC] += kcw * 4u;
    for (int k = MB_R_RINGV; k < MB_N; k++) mb_last[k] = pm_mb_b[k] - before[k];
    mb_nl++;
    mb_frame_rv = pm_mb_b[MB_W_RINGV] - mb_prev_rv; mb_frame_ri = pm_mb_b[MB_W_RINGI] - mb_prev_ri;
    if (mb_frame_rv <= pm_mb_b[MB_W_RINGV] && mb_frame_rv > mb_peak_rv) mb_peak_rv = mb_frame_rv;
    if (mb_frame_ri <= pm_mb_b[MB_W_RINGI] && mb_frame_ri > mb_peak_ri) mb_peak_ri = mb_frame_ri;
    mb_prev_rv = pm_mb_b[MB_W_RINGV]; mb_prev_ri = pm_mb_b[MB_W_RINGI];
    if (words * 4u > mb_peak_cmd) mb_peak_cmd = words * 4u;
}

void pm_mb_key(unsigned kcw) {
    if (!pm_mb_on) return;
    for (int k = MB_R_RINGV; k < MB_N; k++) if (k != MB_R_CMD && k != MB_R_KC) pm_mb_b[k] += mb_last[k];
    pm_mb_b[MB_R_KC] += kcw * 4u;
    mb_nk++;
}
