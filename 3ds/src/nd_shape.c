/* nd_shape.c: the map shape path (plan_s10_path group D, LS-1): the dlc group table (dlc_tab, the static-group compile, the box
 * class of the groups, the replay and the native ranges). Cut from the former pm_gbi.c without logic change (D12). nd_dlc.c compiles the lists. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <sys/stat.h>
#include "pm_shape_pack.h" /* SDPACK1 */
#include "ultra64.h"
#include "pm_setup.h"
#include "gbi_custom.h"
#include "nd_int.h"
#include "nd_cullbox.h"
#include "pm_gpu.h"
#include "nd.h"
#include "nd_snap.h"
#include "nd_op.h"
#include "nd_fs.h"
#include "pm_tex.h"
static __attribute__((cold, noinline)) void dlc_wz_note(const DlcGrp* g, const float (*m)[4], int culled);
#include "pm_port.h"
#include "variables.h"
#include "nd_rnggeom.h"
/* DLC1: the static list compiler and the group runner (S3F-4: the former dlc include, inlined here, same unit) */
/* DLC1: compile and replay of the map shape display lists (docs/plans/DLC.md, kind G). Included by the former pm_gbi.c after draw_tri, so it reads the statics of the interpreter.
 * `dlc` is always on,
 * A shape list is cut into groups: a group starts at a G_VTX at slot 0 after triangles, so a group reads only the vertices that it loads itself. The compiler keeps the box of the
 * object coordinates of each group. At replay a group whose box lies outside one clip plane is skipped: the interpreter rejects every triangle of it as well. A group in view runs
 * the same code as the interpreter (G_VTX copy to the GV1 ring, draw_tri) without the CPU transform of the vertices. A group that is near the camera plane, lit, or does not
 * fit the ring runs through the op executor (DIRECT D10b: nd_nr_list on the op range of the group). */
unsigned pm_dlc_gen = 1; /* bumped when the shape buffer is written (pm_tex_invalidate, decode_yay0) */

DlcEnt* dlc_tab[DLC_TAB];
unsigned dlc_nent;
int dlc_on; int dlc_depth;
DlcCnt dlc_c;
unsigned sp0_grp, sp0_skip; /* SPLIT0C: groups and skips per phase window (sp0c line), counted under phase only */
unsigned dlc_dirty; /* the last replay left vert_live cleared although the interpreter would have left slots live */

/* hash of a list (words up to G_ENDDL) and of the Vtx bytes of its G_VTX ops */
u32 dlc_hash(const uint32_t* l) {
    u32 h = 2166136261u;
    for (unsigned i = 0; i < 4096; i++) {
        const u32 w0 = l[2u * i], w1 = l[2u * i + 1u]; /* DEL5A: the unit pair */
        h = (h ^ w0) * 16777619u; h = (h ^ w1) * 16777619u;
        const unsigned op = w0 >> 24;
        if (op == ND_FS_VTX) {
            unsigned n = (w0 >> 12) & 0xff;
            const unsigned char* v = (const unsigned char*)ptr_of(w1);
            if (v && is_host((u32)v) && n <= 64) for (unsigned k = 0; k < n * 16; k++) h = (h ^ v[k]) * 16777619u;
        }
        if (op == ND_FS_END) break;
    }
    return h;
}
int pm_gpu_rgb_scale_get(void);
void dlc_free(DlcEnt* e) {
    for (unsigned k = 0; k < e->ngrp; k++) { free(e->grp[k].ends); free(e->grp[k].bat_q); }
    free(e->grp); e->grp = NULL; e->gop = NULL; e->ngrp = 0;
    nd_dlc_free(&e->o); /* the vertex and index copies live in the static pools until the next pm_gpu_gstat_reset */
}


__attribute__((noinline)) u32 dlc_geom_at(const DlcEnt* e, const DlcGrp* g, u32 entry, unsigned sg) {
    u32 x = (entry & g->am) | g->om;
    for (unsigned i = 0; i < sg; i++) {
        const u32* op = e->gop[g->goff + i];
        x = (x & op[0]) | op[1];
    }
    return x;
}

/* C3: adjacent gop segments share the same draw geom for every list entry (PSO inputs unchanged). */
__attribute__((noinline)) int dlc_gop_same_geom(const DlcEnt* e, const DlcGrp* g, unsigned sg) {
    u32 a0 = dlc_geom_at(e, g, 0, sg);
    u32 a1 = dlc_geom_at(e, g, 0xffffffffu, sg);
    u32 b0 = dlc_geom_at(e, g, 0, sg + 1u);
    u32 b1 = dlc_geom_at(e, g, 0xffffffffu, sg + 1u);
    return a0 == a1 && b0 == b1 && a0 == b0;
}

/* C3: record draw ranges at compile; merge segments that share PSO geom (ends + gop index before each range). */
__attribute__((cold, noinline)) void dlc_batch_compile(DlcGrp* g, const DlcEnt* e) {
    unsigned sn = g->sn, ng = g->ng;
    g->nbat = 0;
    free(g->bat_q);
    g->bat_q = NULL;
    free(g->ends);
    g->ends = (u16*)malloc((ng + 1u) * sizeof(u16)); /* the triangle index before each geometry op (nd_dlc gat), then the group triangle count */
    if (!g->ends) return;
    unsigned short* ends = g->ends;
    for (unsigned i = 0; i < ng; i++) ends[i] = e->o.gat[g->goff + i];
    ends[ng] = (u16)sn;
    if (!sn) return;
    if (!ng) {
        g->nbat = 1;
        g->bat_q = (u16*)malloc(sizeof(u16));
        if (!g->bat_q) { g->nbat = 0; return; }
        g->bat_q[0] = 0;
        ends[0] = (u16)sn;
        return;
    }
    g->nbat = (u16)(ng + 1u);
    g->bat_q = (u16*)malloc((ng + 1u) * sizeof(u16));
    if (!g->bat_q) { g->nbat = 0; return; }
    unsigned nb = 0, sg = 0;
    while (sg <= ng) {
        unsigned sr = sg;
        while (sr < ng && dlc_gop_same_geom(e, g, sr)) sr++;
        g->bat_q[nb] = (u16)sg;
        ends[nb] = ends[sr];
        nb++;
        sg = sr + 1u;
    }
    ends[nb - 1u] = (u16)sn;
    g->nbat = (u16)nb;
}

void dlc_set_geom(u32 g);
unsigned dlc_gmi(void);
/* S3 M2: the static list compile is nd_dlc (moved from dlc_compile and dlc_static_build): groups, boxes, geometry ops, the Vtx copies in the static vertex area (flag 0)
 * and the triangle indices in the static index area. The DlcEnt keeps the NdObj and the per group view the replay loop reads. A group without pool room keeps sd NULL and
 * runs through the ring (dlc_run_group). */
unsigned short* pm_gpu_gidxs_alloc(unsigned n);
void pm_gpu_gidxs_commit(const unsigned short* p, unsigned n);
uint8_t* nd_env_valloc(unsigned n, unsigned* first) {
    unsigned char* dst = NULL;
    int f = pm_gpu_gstat_alloc(n, &dst);
    if (f < 0) return NULL;
    *first = (unsigned)f;
    return dst;
}
uint16_t* nd_env_ialloc(unsigned n) { return pm_gpu_gidxs_alloc(n); }
u32 dlc_words[2 * (ND_DLC_MAXOPS + 1)];
/* SEAMFIX: the T-point table of the shape file (nd_seam.c), built at the first list compile after pm_dlc_gen changed, freed in dlc_reset */
static NdSeamTab seam_tab;
static unsigned seam_gen;
static int seam_ok;
extern char pm_shape_name[24];
/* SEAMHOST: the T-point table of the shape, built on the host by nd_shape_conv.c: romfs:/shape/<name>.seam (format there). The shape
 * size of the .seam must equal the NDSH size of its .nds. Returns 0 with the table loaded (list addr + the shape base), else -1 with nothing kept. */
static u32 seam_le32(const u8* p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
void pm_prefetch_files_release(void); /* MTX2: waits for the posted pack read (pm_prefetch.c) */
/* SDPACK1: the map pack (pm_shape_pack.h, <name>.pk): one stat, one open and one fread of the whole file (pk_fill). pk_v views its parts in pk_buf.
 * pk_mtx (pm_prefetch.c) guards pk_buf, pk_name and pk_v: the prefetch thread and the game thread both fill and read them. dlcp_open moves the
 * buffer to dlcp_buf (the lists of the map read it until dlcp_close), so one map change reads the pack once. */
void pm_pack_lock(void); void pm_pack_unlock(void); /* pm_prefetch.c */
static u8* pk_buf; static u32 pk_len; static char pk_name[24]; static PmPackView pk_v;
void pm_audio_pump(void); /* pm_main.c */
/* call with the pack lock held: pk_buf holds the pack of name (1), or reads it (1 read) and holds it (1), or fails (0) */
static int pk_fill(const char* name) {
    char path[96];
    struct stat sb;
    FILE* f;
    if (pk_buf && strcmp(pk_name, name) == 0) return 1;
    free(pk_buf); pk_buf = NULL; pk_len = 0; pk_name[0] = 0;
    snprintf(path, sizeof path, "%s/%s.pk", pm_shape_dir, name);
    if (stat(path, &sb) != 0 || sb.st_size <= 0 || (unsigned long long)sb.st_size > PM_PACK_MAX) return 0;
    f = fopen(path, "rb");
    if (!f) return 0;
    pk_buf = (u8*)malloc((size_t)sb.st_size);
    if (!pk_buf || fread(pk_buf, 1, (size_t)sb.st_size, f) != (size_t)sb.st_size) { free(pk_buf); pk_buf = NULL; fclose(f); return 0; }
    fclose(f);
    pk_len = (u32)sb.st_size;
    if (!pm_pack_parse(pk_buf, pk_len, &pk_v)) { free(pk_buf); pk_buf = NULL; pk_len = 0; return 0; }
    snprintf(pk_name, sizeof pk_name, "%s", name);
    return 1;
}
/* the shape of the pack of name into buf (size bytes, relocated by base: the reloc list of the nds part). Parts of 256 KB with the audio ticks
 * between them (AUHITCH). 1 on success. Called on the prefetch thread (shape slot) or the game thread. */
int pm_shape_pack_load(u8* buf, u32 size, const char* name, u32 base) {
    u32 k = 0, nrel = 0, r;
    int ok;
    pm_pack_lock();
    ok = pk_fill(name) && pk_v.size == size;
    if (ok) nrel = pm_pack_rd32(pk_v.nds + 12);
    pm_pack_unlock();
    while (ok && k < size) {
        const u32 c = size - k < 0x40000u ? size - k : 0x40000u;
        pm_pack_lock();
        ok = pk_fill(name) && pk_v.size == size;
        if (ok) memcpy(buf + k, pk_v.nds + 16u + 4u * nrel + k, c);
        pm_pack_unlock();
        k += c;
        pm_audio_pump();
    }
    if (!ok) return 0;
    pm_pack_lock();
    ok = pk_fill(name) && pk_v.size == size;
    for (k = 0; ok && k < nrel; k++) {
        r = pm_pack_rd32(pk_v.nds + 16u + 4u * k);
        if (size < 4u || r > size - 4u) { ok = 0; break; }
        pm_pack_wr32(buf + r, pm_pack_rd32(buf + r) + base);
    }
    pm_pack_unlock();
    return ok;
}
/* SDPACK1: the map pack of name read into pk_buf (the prefetch thread; the readers take it from there). 1 when it is held. */
int pm_shape_pack_fetch(const char* name) {
    int ok;
    pm_pack_lock();
    ok = pk_fill(name);
    pm_pack_unlock();
    return ok;
}
/* SEAMHOST: the T-point table of the shape (the seam part of the pack, format in nd_shape_conv.c write_seam): returns 0 with the table loaded (list addr + the shape base), else -1 with nothing kept. */
static int seam_parse(NdSeamTab* t, const u8* s, u32 slen, u32 nds_size) {
    u32 k, n, rem;
    const u8* p;
    unsigned* st[12] = { &t->tp_all, &t->tp_id, &t->tp_int, &t->tp_mtx, &t->skip_ref, &t->ntri, &t->nvert, &t->nbedge, &t->nl_cls[0], &t->nl_cls[1], &t->nl_cls[2], &t->far };
    if (slen < 72u || memcmp(s, "NDSM", 4) != 0) return -1;
    if (seam_le32(s + 4) != 1 || seam_le32(s + 8) != nds_size || seam_le32(s + 12) != 0) return -1;
    t->nlist = seam_le32(s + 16);
    t->ntp = seam_le32(s + 20);
    if (t->nlist > 0x10000u || t->ntp > 0x100000u) return -1;
    for (k = 0; k < 12; k++) *st[k] = seam_le32(s + 24 + k * 4);
    p = s + 72u; rem = slen - 72u;
    if (t->nlist) {
        n = t->nlist * (u32)sizeof(NdSeamList);
        if (rem < n) return -1;
        t->list = (NdSeamList*)malloc(n);
        if (!t->list) return -1;
        memcpy(t->list, p, n);
        p += n; rem -= n;
        for (k = 0; k < t->nlist; k++) t->list[k].addr += (u32)(uintptr_t)gMapShapeData;
    }
    if (t->ntp) {
        n = t->ntp * (u32)sizeof(NdTp);
        if (rem < n) return -1;
        t->tp = (NdTp*)malloc(n);
        if (!t->tp) return -1;
        memcpy(t->tp, p, n);
    }
    return 0;
}
__attribute__((cold, noinline)) static int seam_load(NdSeamTab* t) {
    int r = -1;
    memset(t, 0, sizeof *t);
    pm_pack_lock();
    if (pk_fill(pm_shape_name)) r = seam_parse(t, pk_v.seam, pk_v.seam_len, pk_v.size);
    pm_pack_unlock();
    if (r) nd_seam_free(t);
    return r;
}
__attribute__((cold, noinline)) static const NdSeamTab* seam_get(void) {
    if (seam_gen == pm_dlc_gen) return seam_ok ? &seam_tab : NULL;
    nd_seam_free(&seam_tab);
    seam_gen = pm_dlc_gen;
    unsigned t0 = pm_ticks();
    const int from_file = seam_load(&seam_tab) == 0;
    seam_ok = from_file || nd_seam_build(&seam_tab, gMapShapeData, 0x40000u) == 0;
    const unsigned dt = pm_ticks() - t0; unsigned us = dt / 268u; if (pm_xf.on) pm_xf.seam_t += dt; /* XFT */
    if (!seam_ok) { pm_log_evt("seamfix map %s nomem us %u", pm_shape_name, us); return NULL; }
    pm_log_evt("seamfix map %s tp %u ins %u mtx %u skip_ref %u lists %u tri %u bedge %u kb %u us %u src %s", pm_shape_name, seam_tab.tp_all, seam_tab.ntp,
        seam_tab.tp_mtx, seam_tab.skip_ref, seam_tab.nlist, seam_tab.ntri, seam_tab.nbedge, (seam_tab.ntp * (unsigned)sizeof(NdTp) + seam_tab.nlist * (unsigned)sizeof(NdSeamList) + 1023u) >> 10, us,
        from_file ? "file" : "build");
    return &seam_tab;
}
__attribute__((cold, noinline)) static void seam_reset(void) { nd_seam_free(&seam_tab); seam_gen = 0; seam_ok = 0; }
/* S7MAP: the static lists compiled at build time. romfs:/shape/<map>.dlc (nd_shape_conv.c write_dlc, the format is described there) holds the
 * nd_dlc_compile result of each list and variant (variant 1 with the T points of the seam table, 0 without). dlcp_load copies it into the pools in place of the
 * run-time compile: the vertices and indices are read into the pool memory and rebased by the first pool vertex number. The index stays in the heap and
 * the file stays open until dlc_reset. MAPCONV: the converter writes a section for every list of the shape tree and every variant the device asks for (variant 0 also serves
 * the pool full case); a list the compiler refuses has a refusal section (ngrp 0xffff, the code in byte 0). The device compiles no list. The host test mapconv.sh checks
 * every section against the compiler (the dlcchk compare moved there). */
typedef struct { u32 list, var, off, size; } DlcPreIdx;
static const u8* dlcp_f;   /* non-NULL while open: the .dlc part of dlcp_buf (the whole pack buffer, moved from pk_buf by dlcp_open) */
static u32 dlcp_flen;      /* its size */
static const u8* dlcp_p;   /* the read cursor of dlcp_load (dlc_seek, dlc_rd) */
static u32 dlcp_rem;
static u8* dlcp_buf;
static DlcPreIdx* dlcp_idx;
static unsigned dlcp_n, dlcp_gen;
static u32 dlcp_nds; /* shape size of the open .dlc */
unsigned nd_dlcp_pre, nd_dlcp_rt, nd_dlcp_full; /* lists since the last dlcpre line: loaded from the file, without a section (a fault: nd_dlcp_rt), without pool room (groups only) */
__attribute__((cold, noinline)) static void dlcp_release(void) {
    free(dlcp_idx); free(dlcp_buf);
    dlcp_f = NULL; dlcp_flen = 0; dlcp_p = NULL; dlcp_rem = 0; dlcp_idx = NULL; dlcp_buf = NULL; dlcp_n = 0;
}
__attribute__((cold, noinline)) static void dlcp_close(void) { dlcp_release(); dlcp_gen = 0; }
/* the read cursor of dlcp_load: a seek to off in the .dlc part and reads in order (the FILE calls of the old reader) */
static int dlc_seek(u32 off) { if (!dlcp_f || off > dlcp_flen) return 0; dlcp_p = dlcp_f + off; dlcp_rem = dlcp_flen - off; return 1; }
static int dlc_rd(void* d, u32 n) { if (n > dlcp_rem) return 0; memcpy(d, dlcp_p, n); dlcp_p += n; dlcp_rem -= n; return 1; }
__attribute__((cold, noinline)) static int dlcp_open(void) {
    int ok = 0;
    if (dlcp_gen == pm_dlc_gen) return dlcp_f != NULL;
    dlcp_close();
    dlcp_gen = pm_dlc_gen;
    pm_pack_lock();
    if (pk_fill(pm_shape_name)) { /* one pack read per map change: the buffer moves to the lists of this map */
        dlcp_buf = pk_buf; pk_buf = NULL; pk_len = 0; pk_name[0] = 0;
        dlcp_nds = pk_v.size;
        dlcp_f = pk_v.dlc; dlcp_flen = pk_v.dlc_len; /* the same block as dlcp_buf */
        ok = 1;
    }
    pm_pack_unlock();
    if (!ok) return 0;
    if (dlcp_flen < 16u || memcmp(dlcp_f, "NDDC", 4) != 0 || seam_le32(dlcp_f + 4) != 3 || seam_le32(dlcp_f + 8) != dlcp_nds) { dlcp_release(); return 0; }
    dlcp_n = seam_le32(dlcp_f + 12);
    if (dlcp_n > 0x10000u || (dlcp_n && 16u + (dlcp_n + 1u) * 8u > dlcp_flen)) { dlcp_release(); return 0; }
    if (dlcp_n) { /* dlcp_n + 1 entries of key (list | variant) and offset: the size of a section is the next offset minus its own */
        const u8* b = dlcp_f + 16;
        u32 k;
        dlcp_idx = (DlcPreIdx*)malloc(dlcp_n * sizeof(DlcPreIdx));
        if (!dlcp_idx) { dlcp_release(); return 0; }
        for (k = 0; k < dlcp_n; k++) {
            const u32 key = seam_le32(b + 8 * k);
            dlcp_idx[k].list = key & ~7u; dlcp_idx[k].var = key & 7u; dlcp_idx[k].off = seam_le32(b + 8 * k + 4); dlcp_idx[k].size = seam_le32(b + 8 * k + 12) - dlcp_idx[k].off;
        }
    }
    return 1;
}
/* MAPLAG (b): the file part of the static list build of a new shape file: the T-point table (seam_get) and the .dlc file (dlcp_open).
 * decode_yay0 (pm_map.c) calls it in the load step on the logic thread (core 1 on the O3DS; inline in the serial mode), after pm_walk_drain:
 * no walk and no queued entry reads these statics then, and the walker's pm_dlc_gen bump of the shape invalidation (pm_tex.c:1252) has run.
 * The next walker entry is queued after these writes (nd_wq.c wq_put barrier). dlc_reset keeps the tables of the current pm_dlc_gen, so the
 * first drawn step reads them and does not load them. Same files, same bytes as the walker build: only the thread and the time change. */
__attribute__((cold, noinline)) void pm_dlc_preload(void) {
    if (!seam_get()) { pm_prefetch_files_release(); return; } /* as nd_sg_build: no seam table, no .dlc read; MTX2 */
    const unsigned t0 = pm_ticks();
    (void)dlcp_open();
    pm_prefetch_files_release(); /* MTX2 */
    if (pm_xf.on) pm_xf.dlcp_t += pm_ticks() - t0; /* XFT */
}
/* 1: o filled from the file, 0: no section (nothing allocated), 2: the section is a refusal (*refuse is the code), -1: no pool room or a read fault.
 * nopool: the groups, the geometry ops and the counts only (the pool full case: no vertex and index copies, vfirst 0, as the compile without the pools). */
__attribute__((cold, noinline)) static int dlcp_load(NdObj* o, u32 loff, unsigned var, int nopool, int* refuse) {
    unsigned lo = 0, hi, k, nv;
    const DlcPreIdx* x = NULL;
    u8 h[24];
    u8* b = NULL;
    u8* rn = NULL;
    u32 sv = 0, si = 0, sg = 0, nvtx = 0, nidx = 0, ngrp, ngop, av, ai, bsz, nrun, nlit;
    { const unsigned t0 = pm_ticks(); const int ok = dlcp_open(); if (pm_xf.on) pm_xf.dlcp_t += pm_ticks() - t0; if (!ok) return 0; } /* XFT */
    hi = dlcp_n;
    while (lo < hi) {
        unsigned m = (lo + hi) >> 1;
        const DlcPreIdx* c = &dlcp_idx[m];
        if (c->list < loff || (c->list == loff && c->var < var)) lo = m + 1; else hi = m;
    }
    if (lo < dlcp_n && dlcp_idx[lo].list == loff && dlcp_idx[lo].var == var) x = &dlcp_idx[lo];
    if (!x || !dlc_seek(x->off) || !dlc_rd(h, 24)) return 0;
    ngrp = h[10] | (h[11] << 8); ngop = h[12] | (h[13] << 8); nrun = h[14] | (h[15] << 8); nlit = h[16] | (h[17] << 8);
    if (ngrp == 0xffffu) { /* a refusal section */
        if (x->size != 24u || !h[0]) return 0;
        *refuse = h[0];
        return 2;
    }
    if (ngrp > ND_DLC_MAXGRP || ngop > ND_DLC_MAXGOP) return 0;
    bsz = ngrp * 20u + ngop * 10u;
    b = (u8*)malloc(bsz + 1u);
    rn = (u8*)malloc(nrun * 4u + 1u);
    if (!b || !rn || (bsz && !dlc_rd(b, bsz)) || (nrun && !dlc_rd(rn, 4 * nrun))) goto none;
    for (k = 0; k < ngrp; k++) { const u8* q = b + 20u * k; nvtx += q[12]; nidx += 3u * (q[13] | (q[14] << 8)); }
    av = nvtx + (h[22] | (h[23] << 8)); ai = nidx + 3u * (h[20] | (h[21] << 8));
    if (nlit > nvtx || nrun > nvtx || 24u + bsz + nrun * 4u + nlit * 14u + (nidx * 7u + 7u) / 8u != x->size) goto none;
    memset(o, 0, sizeof *o);
    o->nops = h[8] | (h[9] << 8); o->ngrp = (u16)ngrp; o->ngop = ngop; o->nvtx = nvtx; o->nidx = nidx; o->nins = h[18] | (h[19] << 8);
    o->grp = ngrp ? (NdGrp*)calloc(ngrp, sizeof(NdGrp)) : NULL;
    o->gop = ngop ? (u32(*)[2])malloc(ngop * 8u) : NULL;
    o->gat = ngop ? (u16*)malloc(ngop * 2u) : NULL;
    if ((ngrp && !o->grp) || (ngop && (!o->gop || !o->gat))) goto fault;
    if (!nopool) {
        o->vtx = av ? nd_env_valloc(av, &o->vfirst) : NULL; /* the pools, as nd_dlc_compile asks for them */
        if (av && !o->vtx) goto fault;
        o->idx = ai ? nd_env_ialloc(ai) : NULL;
        if (ai && !o->idx) goto fault;
        o->pooled = 1;
    }
    for (k = 0, nv = 0; !nopool && k < nrun; k++) { /* the vertices: runs of shape Vtx (flag word 0) and the literals of the file (14 bytes: without the flag word) */
        const u32 w = seam_le32(rn + 4 * k), cnt = w & 0xffu, so = (w >> 8) << 2;
        if (cnt > nvtx - nv) goto fault;
        if ((w >> 8) == 0xffffffu) {
            for (u32 t = 0; t < cnt; t++) {
                u8* d = o->vtx + 16u * (nv + t);
                if (!dlc_rd(d, 6) || !dlc_rd(d + 8, 8)) goto fault;
                d[6] = d[7] = 0;
            }
        } else {
            if (so > dlcp_nds || cnt * 16u > dlcp_nds - so) goto fault;
            memcpy(o->vtx + 16u * nv, (const u8*)gMapShapeData + so, cnt * 16u);
            for (u32 t = 0; t < cnt; t++) o->vtx[16u * (nv + t) + 6] = o->vtx[16u * (nv + t) + 7] = 0;
        }
        nv += cnt;
    }
    if (!nopool && nv != nvtx) goto fault;
    for (k = 0; k < ngop; k++) { o->gop[k][0] = seam_le32(b + ngrp * 20u + 8u * k); o->gop[k][1] = seam_le32(b + ngrp * 20u + 8u * k + 4u); }
    for (k = 0; k < ngop; k++) o->gat[k] = (u16)(b[ngrp * 20u + ngop * 8u + 2u * k] | (b[ngrp * 20u + ngop * 8u + 2u * k + 1u] << 8));
    { /* the groups: the derived fields (see nd_shape_conv.c) */
        u32 cam = seam_le32(h), com = seam_le32(h + 4);
        for (k = 0; k < ngrp; k++) {
            const u8* q = b + 20u * k;
            NdGrp* g = &o->grp[k];
            for (int j = 0; j < 3; j++) { g->lo[j] = (int16_t)(q[2 * j] | (q[2 * j + 1] << 8)); g->hi[j] = (int16_t)(q[6 + 2 * j] | (q[7 + 2 * j] << 8)); }
            g->nvtx = q[12]; g->ntri = (u16)(q[13] | (q[14] << 8)); g->ng = (u16)(q[15] | (q[16] << 8)); g->tsv_exit = q[17];
            g->op0 = q[18] | (q[19] << 8); g->op1 = k + 1u < ngrp ? (u32)(b[20u * (k + 1u) + 18] | (b[20u * (k + 1u) + 19] << 8)) : o->nops - 1u;
            g->am = cam; g->om = com;
            g->vbase = sv + o->vfirst; g->ibase = si; g->gbase = sg;
            if (sg + g->ng > ngop) goto fault;
            for (u32 j = 0; j < g->ng; j++) { cam &= o->gop[sg + j][0]; com = (com & o->gop[sg + j][0]) | o->gop[sg + j][1]; }
            sv += g->nvtx; si += 3u * g->ntri; sg += g->ng;
        }
        o->exit_am = cam; o->exit_om = com;
    }
    if (nidx && !nopool) { /* the indices: 7 bit fields relative to the group's first vertex */
        const u32 pb = (nidx * 7u + 7u) / 8u;
        u8* ib = (u8*)malloc(pb + 1u);
        if (!ib || !dlc_rd(ib, pb)) { free(ib); goto fault; }
        for (k = 0; k < ngrp; k++) {
            const NdGrp* g = &o->grp[k];
            const u32 n3 = 3u * g->ntri;
            for (u32 j = 0; j < n3; j++) {
                const u32 bp = (g->ibase + j) * 7u, bi = bp >> 3, sh = bp & 7u;
                const u32 v = (ib[bi] | (sh > 1u ? (u32)ib[bi + 1u] << 8 : 0u)) >> sh & 0x7fu;
                o->idx[g->ibase + j] = (u16)(v + g->vbase);
            }
        }
        free(ib);
    }
    free(b); free(rn);
    return 1;
fault:
    free(b); free(rn); free(o->grp); free(o->gop); free(o->gat);
    memset(o, 0, sizeof *o);
    return -1;
none:
    free(b); free(rn);
    return 0;
}
/* the dlcpre line: per frame that built lists (pm_gpu_end) */
__attribute__((cold, noinline)) void nd_dlcp_line(unsigned f) {
    pm_log_evt("dlcpre f%u pre %u miss %u full %u", f, nd_dlcp_pre, nd_dlcp_rt, nd_dlcp_full);
    nd_dlcp_pre = nd_dlcp_rt = nd_dlcp_full = 0;
}
extern int nd_mtx_static; /* SEAM2: the last model matrix load was a static matrix (nd_mtx_set.c) */
__attribute__((cold, noinline)) int nd_sg_build(DlcEnt* e, const void* l, int stat) {
    const NdSeamTab* st = seam_get();
    const NdSeamList* sl = st ? nd_seam_find(st, (u32)(uintptr_t)l) : NULL;
    const int use_tp = sl && sl->cnt && (sl->cls < 2 || stat); /* SEAM2: a T point list under a moving matrix is split in object space: not used */
    if (sl && sl->cnt && !use_tp) pm_log_evt("seamfix dyn map %s list %08x skip %u", pm_shape_name, (u32)(uintptr_t)l, (unsigned)sl->cnt);
    int rc = NDR_OK, pooled = 1, refuse = 0;
    const u32 loff = (u32)(uintptr_t)l - (u32)(uintptr_t)gMapShapeData;
    int pre = dlcp_load(&e->o, loff, use_tp ? 1u : 0u, 0, &refuse); /* MAPCONV: the build time result of every list */
    if (pre < 0) { /* no room in the static areas: the groups of the section without the T points and without the copies, every group runs through the ring */
        dlc_c.sfull++; nd_dlcp_full++;
        if (use_tp) pm_log_evt("seamfix pool map %s list %08x skip %u", pm_shape_name, (u32)(uintptr_t)l, (unsigned)sl->cnt);
        pre = dlcp_load(&e->o, loff, 0, 1, &refuse);
        pooled = 0;
        if (pre < 0) { rc = NDR_LONG; pre = 2; }
    }
    if (pre == 1) nd_dlcp_pre += (unsigned)pooled;
    else if (pre == 2) { if (!rc) rc = refuse; }
    else if (pre == 0) { /* no section: a fault of the converter or of the file, the list is refused */
        nd_dlcp_rt++;
        pm_log_evt("dlcpre missing map %s list %08x var %u", pm_shape_name, (u32)(uintptr_t)l, (unsigned)use_tp);
        rc = NDR_OP;
    }
    if (rc) return rc;
    e->nops = e->o.nops; e->exit_am = e->o.exit_am; e->exit_om = e->o.exit_om; e->ngrp = e->o.ngrp; e->gop = e->o.gop;
    e->grp = e->ngrp ? (DlcGrp*)calloc(e->ngrp, sizeof(DlcGrp)) : NULL;
    if (e->ngrp && !e->grp) { nd_dlc_free(&e->o); e->ngrp = 0; e->gop = NULL; return NDR_LONG; }
    for (unsigned k = 0; k < e->ngrp; k++) {
        DlcGrp* g = &e->grp[k]; const NdGrp* q = &e->o.grp[k];
        g->op0 = q->op0; g->op1 = q->op1; g->am = q->am; g->om = q->om; memcpy(g->lo, q->lo, 6); memcpy(g->hi, q->hi, 6);
        g->nvtx = q->nvtx; g->ntri = q->ntri; g->goff = (u16)q->gbase; g->ng = q->ng; g->tsv_exit = q->tsv_exit;
        if (pooled) { g->sn = q->ntri; g->sd = e->o.idx + q->ibase; dlc_batch_compile(g, e); }
    }
    if (pooled) {
        if (e->o.nvtx) pm_gpu_gstat_commit(e->o.vfirst, e->o.nvtx);
        if (e->o.nidx) pm_gpu_gidxs_commit(e->o.idx, e->o.nidx);
    }
    return 0;
}

unsigned dbg_dsg, dbg_seg; /* S3N-3c debug: the static refusal codes */
/* DLC2: one range of static triangles with the state of the current epoch. Returns 0 when the raw path refuses (nothing was queued). */
static unsigned seg_osc_ep; /* DARK: the epoch of the last colour image check of a static range */
__attribute__((noinline)) int dlc_seg(const unsigned short* idx, unsigned nt, unsigned gmi) {
    unsigned tss = ND_TSS();
    /* DARK: a static range draws into the colour image of its epoch, as draw_tri does. The darkness stencil quad (Gfx_DarknessStencilQuad,
     * a static list on the SGEN-1 entity path) draws into the 64 x 64 image in the z-buffer memory; without this check it drew on the screen. */
    if (seg_osc_ep != gv_epoch) { nd_img_check(); seg_osc_ep = gv_epoch; }
    if (nd_ls_on) nd_lsr_seg(nd_ls_ord);
    const unsigned char sn = nd_snap_arm; /* NCONV1D2: the snap steps of draw_tri (nd_geom.c). BOX1: also with nd_ls_on 0 (a device record range: its own armed tri snap, as draw_tri takes it) */
    if (sn && ep_epoch == gv_epoch && nd_snap_bnew(nd_ep_bs)) gv_epoch++;
    nd_snap_rpend = nd_ls_on | sn; if (sn) { nd_snapchk_tri(); if (ep_epoch == gv_epoch) nd_snap_rpend = 0; }
    if (!sn && !nd_ls_on && ep_epoch != gv_epoch) { extern void nd_seg_render(const NdGs*); nd_seg_render(nd_gs); } /* WINDOWS5: no snap armed: the list's walker state (not the last snap) */
    if (ep_epoch != gv_epoch) gv_epoch_enter();
    nd_snap_rpend = 0; /* NCONV1D2 */
    dbg_seg = 0;
    if (ep_why >= 0) { dbg_seg = 1 + (unsigned)ep_why; return 0; }
    if (ep_cullboth) { n_out += (int)nt; return 1; }
    if (ep_t1f) { dbg_seg = 1 + GVR_TEX1; return 0; } /* T1F: a range cannot carry the per triangle window fold */
    if (ep_pepoch != gv_epoch || ep_ptss != tss) {
        gv_params_calc(tss, &ep_p);
        pm_gpu_set_rgb_scale(ep_p.boost ? 2 : 1);
        ep_pepoch = gv_epoch; ep_ptss = tss;
    }
    int gr = pm_gpu_grange((const float(*)[4][4])gm_tab, gmi, ep_p.vp, ep_p.uvso, ep_p.cm, ep_p.ca, ep_p.zm, ep_ct, ep_p.fxon ? &ep_p.fx : NULL, idx, 3u * nt);
    if (!gr) { ep_open = 0; dbg_seg = 9; return 0; }
    if (gr == 2) dlc_c.batch++;
    ep_n += nt;
    ep_open = 1; ep_open_gen = pm_gpu_flush_gen(); ep_open_epoch = gv_epoch; ep_open_tss = tss;
    n_cmd += (int)nt; gp_ntri += nt; n_in += (int)nt; st_gpu_tri += nt; gv_tri_n += nt; PH_ADD(C_GVTRI, nt);
    dlc_c.stri += nt;
    return 1;
}

/* DLC2/C3: a group in view from the static area. Returns 0 when nothing was queued and the group must run through the ring. */
__attribute__((noinline)) int dlc_static_group(const DlcEnt* e, const DlcGrp* g, unsigned gmi, u32 gg) {
    u32 bad = (gv_lit_ok() ? 0 : G_LIGHTING) | (fogmix_on && !gv_fog_gpu_ok() ? G_FOG : 0), x = nd_gs->geom;
    const u32 lm = G_LIGHTING | G_TEXTURE_GEN, x0 = x & lm; /* the RSP lights at the vertex load: the lighting state must not change inside the group, else the interpreter runs it */
    dbg_dsg = 0;
    if (x & bad) { dbg_dsg = 1; return 0; }
    for (unsigned q = 0; q < g->ng; q++) { x = (x & e->gop[g->goff + q][0]) | e->gop[g->goff + q][1]; if ((x & bad) || (x & lm) != x0) { dbg_dsg = 2; return 0; } }
    if (!g->nbat || !g->bat_q || !pm_gpu_gidx_room(3u * g->sn)) { dbg_dsg = 3; return 0; }
    const unsigned short* ends = g->ends;
    unsigned t = 0, gop = 0;
    int drawn = 0;
    u32 geom_at = gg;
    for (unsigned b = 0; b < g->nbat; b++) {
        while (gop < g->bat_q[b])
            geom_at = (geom_at & e->gop[g->goff + gop][0]) | e->gop[g->goff + gop++][1];
        unsigned end = ends[b];
        if (end > t) {
            dlc_set_geom(geom_at);
            if (!dlc_seg(g->sd + 3u * t, end - t, gmi)) { if (!drawn) { dbg_dsg = 4; return 0; } dlc_c.sfail++; return 1; }
            drawn = 1;
            t = end;
        }
    }
    if (drawn && g->nbat < g->ng + 1u) dlc_c.batch += g->ng + 1u - g->nbat;
    return drawn;
}

__attribute__((noinline)) DlcEnt* dlc_find(const void* l) {
    u32 a = (u32)l;
    unsigned k = ((a >> 3) * 2654435761u) >> 21 & (DLC_TAB - 1);
    for (unsigned n = 0; n < DLC_TAB; n++, k = (k + 1) & (DLC_TAB - 1)) {
        DlcEnt* e = dlc_tab[k];
        if (!e) {
            if (dlc_nent >= DLC_TAB * 3 / 4) { dlc_c.full++; return NULL; }
            e = (DlcEnt*)calloc(1, sizeof *e);
            if (!e) return NULL;
            e->addr = a; dlc_tab[k] = e; dlc_nent++;
            return e;
        }
        if (e->addr == a) return e;
    }
    return NULL;
}

__attribute__((noinline)) void dlc_set_geom(u32 g) {
    if (g == nd_gs->geom) return;
    nd_gs->geom = g;
    pm_gpu_set_mode((g & G_ZBUFFER) != 0, (g & G_LIGHTING) != 0);
    gv_epoch++;
}

/* The matrix id of `combined` (the same search as the G_VTX code), GV_NONE when the table is full. */
__attribute__((noinline)) unsigned dlc_gmi(void) { return gv_matrix_id(0); }

/* Box test against the clip planes of clip_bits4: nd_cullbox.h (nd_box_out, the planes and the stereo rule). */
extern int pm_cpu_cull; /* FLK9: pm_options.c, the CPU cull switch: 0 (boot) makes no box out */
__attribute__((noinline)) int dlc_box_out(const DlcGrp* g, const float (*m)[4]) {
    const float lo[3] = { g->lo[0], g->lo[1], g->lo[2] }, hi[3] = { g->hi[0], g->hi[1], g->hi[2] };
    /* STEREO: one matrix for both eyes; the shader moves N64 clip x by e (w - cw), e = +-nd_eye_cull_e, for a perspective matrix. An x plane is out
     * only when the box is out of it for both eyes (each eye is a w factor b + e and a constant -e cw). */
    return nd_box_out_sw(lo, hi, m, nd_eye_cull_e, nd_eye_cull_k * nd_proj_wn, !pm_cpu_cull); /* e and e * cw (EYECW: cw = conv * nd_proj_wn) */
}
/* INTERPB1 (docs/handoff/plan_interp.md): an L frame draws each list twice, the L view (combined, the interpolated camera) and the K copy
 * (combined_k, the key camera, the same command words and group ranges). A group is out only when it is out under both views. */
extern float combined_k[4][4];
extern int pm_tw_on;
static inline int dlc_out_view(const DlcGrp* g) {
    const float lo[3] = { g->lo[0], g->lo[1], g->lo[2] }, hi[3] = { g->hi[0], g->hi[1], g->hi[2] };
    return nd_box_out_view_sw(lo, hi, (const float(*)[4])combined, (const float(*)[4])combined_k, pm_tw_on, nd_eye_cull_e, nd_eye_cull_k * nd_proj_wn, !pm_cpu_cull);
}


/* AND of clip_bits4 on the 8 corners of an object-space box (subset P for GP1 out loads). */
__attribute__((noinline)) unsigned char gp1_box_subset(const s16 lo[3], const s16 hi[3], const float (*m)[4]) {
    unsigned bits = 0x3f;
    for (int i = 0; i < 8; i++) {
        float x = (float)((i & 1) ? hi[0] : lo[0]), y = (float)((i & 2) ? hi[1] : lo[1]), z = (float)((i & 4) ? hi[2] : lo[2]);
        float p[4];
        for (int c = 0; c < 4; c++) p[c] = m[0][c] * x + m[1][c] * y + m[2][c] * z + m[3][c];
        bits &= (unsigned)clip_bits4(p);
    }
    return (unsigned char)bits;
}

/* 1 when every corner is inside all clip planes of clip_bits4. */
__attribute__((noinline)) int gp1_box_in(const s16 lo[3], const s16 hi[3], const float (*m)[4]) {
    static const struct { signed char a, b; } pl[5] = { { 0, 1 }, { 0, -1 }, { 1, 1 }, { 1, -1 }, { 2, -1 } };
    for (int p = 0; p < 5; p++) {
        float k = m[3][pl[p].a] + (float)pl[p].b * m[3][3], mn = k, mx = k, mag = k < 0 ? -k : k;
        for (int q = 0; q < 3; q++) {
            float c = m[q][pl[p].a] + (float)pl[p].b * m[q][3], x = c * (float)lo[q], y = c * (float)hi[q];
            if (x < y) { mn += x; mx += y; } else { mn += y; mx += x; }
            mag += (x < 0 ? -x : x) > (y < 0 ? -y : y) ? (x < 0 ? -x : x) : (y < 0 ? -y : y);
        }
        float eps = mag * 1e-5f + 1e-3f;
        if (pl[p].b > 0 ? mn < -eps : mx > eps) return 0;
    }
    return 1;
}

/* GP1: exact hybrid box per non-DLC G_VTX load. */
int gp1_box_class(const s16 lo[3], const s16 hi[3], const float (*m)[4], unsigned char* pbits) {
    DlcGrp g;
    g.lo[0] = lo[0]; g.lo[1] = lo[1]; g.lo[2] = lo[2];
    g.hi[0] = hi[0]; g.hi[1] = hi[1]; g.hi[2] = hi[2];
    int out = dlc_box_out(&g, m);
    if (gp1_box_in(lo, hi, m)) return GP1_IN;
    if (out) {
        *pbits = gp1_box_subset(lo, hi, m);
        return GP1_OUT;
    }
    return GP1_CROSS;
}


/* One group in view: the interpreter code for G_VTX (GV1 ring copy, no CPU transform) and draw_tri. Returns 0 on success. */
__attribute__((noinline)) void dlc_run_group(const uint32_t* l, const DlcGrp* g, unsigned gmi) {
    unsigned tss = ND_TSS();
    for (u32 j = g->op0; j < g->op1; j++) {
        const u32 w0 = l[2u * j], w1 = l[2u * j + 1u]; /* DEL5A: the unit pair */
        switch (w0 >> 24) {
        case ND_FS_VTX: {
            unsigned n = (w0 >> 12) & 0xff, v0n = (w0 >> 1) & 0x7f, v0 = v0n >= n ? v0n - n : 0;
            const Vtx* src = (const Vtx*)ptr_of(w1);
            if (v0 + n > 64) n = 64 - v0;
            PH_ADD(C_VTXLOAD, n);
            nd_vtx_pend_n = 0u;
            if (v0 == 0 && tri_since_vtx) memset(vert_live, 0, sizeof vert_live);
            tri_since_vtx = 0;
            int r = pm_gpu_gvtx_load(src, n);
            if (r < 0) { dlc_c.ringfail++; gv_fb[GVR_RING]++; break; } /* cannot happen: the room test counted every vertex and every copy */
            gv_load_n += n; PH_ADD(C_GVLOAD, n);
            for (unsigned i = 0; i < n; i++) {
                unsigned s = v0 + i;
                vert_ring[s] = (unsigned short)(r + (int)i);
                vert_gmi[s] = (unsigned short)gmi;
                vert_tss[s] = tss;
                vert_live[s] = 1;
                vert_scr[s] = 0;
                vert_gvf[s] = 0;
                vert_cb[s] = 0;
                vert_cbk[s] = 0;
            }
            break;
        }
        case ND_FS_TRI1:
            tri_prep_ok = 0;
            draw_tri(w0);
            break;
        case ND_FS_TRI2:
            tri_prep_ok = 0;
            draw_tri(w0);
            draw_tri(w1);
            break;
        case ND_FS_GEOM:
            nd_gs->geom = (nd_gs->geom & (w0 & 0xffffffu)) | w1; pm_gpu_set_mode((nd_gs->geom & G_ZBUFFER) != 0, (nd_gs->geom & G_LIGHTING) != 0); /* NATFB: set_geom in place */
            gv_epoch++;
            break;
        default:
            break;
        }
    }
}

/* the shape buffer was written: every entry is stale */
__attribute__((cold, noinline)) void dlc_reset(void) {
    for (unsigned k = 0; k < DLC_TAB; k++) if (dlc_tab[k]) { dlc_free(dlc_tab[k]); free(dlc_tab[k]); dlc_tab[k] = NULL; }
    dlc_nent = 0;
    pm_gpu_gstat_reset();
    if (seam_gen != pm_dlc_gen || !seam_ok) seam_reset(); /* MAPLAG: keep the tables pm_dlc_preload built for this shape (a failed one is built again after the frees above) */
    if (dlcp_gen != pm_dlc_gen || !dlcp_f) dlcp_close();
}
unsigned dlc_seen_gen;
/* A G_DL to l. Returns 1 when the list is done (replayed), 0 when the interpreter must run it. */

/* S3N-3c debug: the walker DLC counters (calls, groups, skips, static, ring, lit, material, static refusals) for the ndmcheck nraw log */
void pm_gbi_dlcc(unsigned* o) {
    o[0] = dlc_c.hit + dlc_c.compile; o[1] = dlc_c.grp; o[2] = dlc_c.skip; o[3] = dlc_c.srep; o[4] = dlc_c.i_ring; o[5] = dlc_c.i_mat; o[6] = dlc_c.i_lit; o[7] = dlc_c.sfail + dlc_c.replay;
    o[8] = dbg_dsg; o[9] = dbg_seg;
}
/* S3N-3c: the static ranges of a shape list for nd_model_draw. The groups that nd_sg_try replays statically (box test, room in the pools), one range per batch as
 * dlc_static_group cuts them. No replay and no counters. Returns the count; -1 when nd_sg_try would not replay the list statically (the fallback); -2 when out is full. */
int pm_gpu_grange_would(const float m[4][4], unsigned nidx, const unsigned short* idx);
int pm_gpu_grange_why(const float m[4][4], unsigned nidx, const unsigned short* idx); /* S4-1 (diagnostic) */
int pm_gpu_grange_native_would(const float m[4][4], unsigned nidx, const unsigned short* idx); /* S5-1 (b); WIDE1-1: idx = the indices of the range, tested for edge vertices in wide mode */
/* SBKW-M (diagnostic, switch dlchash): per frame 200 to 211, the lists the native ranges read, and how many of them have live Vtx bytes
 * that differ from the bytes compiled into their static copy (e->hash = dlc_hash at build). Logs the first two stale lists per frame with their first G_VTX source. */
extern void pm_log_prof_line(const char* fmt, ...);
static void sbkw_dlchash(const uint32_t* l, const DlcEnt* e) {
    unsigned f = pm_frame_count();
    static unsigned lf_, nl_, ns_;
    if (f < 200u) return;
    if (f != lf_) { if (lf_ && lf_ <= 211u) pm_log_prof_line("dlch f%u lists %u stale %u", lf_, nl_, ns_); lf_ = f; nl_ = 0; ns_ = 0; }
    if (f > 211u) return;
    nl_++;
    u32 live = dlc_hash(l);
    if (live == e->hash) return;
    ns_++;
    if (ns_ > 2) return;
    u32 src = 0; u32 nv = 0;
    for (unsigned i = 0; i < 4096; i++) {
        const uint32_t w0 = l[2u * i]; if ((w0 >> 24) == ND_FS_VTX) { if (!src) src = l[2u * i + 1u]; nv++; } if ((w0 >> 24) == ND_FS_END) break;
    }
    pm_log_prof_line("dlch f%u list %08x live %08x pool %08x vtx0 %08x nvtx %u ngrp %u", f, (u32)(uintptr_t)l, live, e->hash, src, nv, (unsigned)e->ngrp);
}

/* S4-1 (diagnostic): the refusal of pm_dlc_native_ranges by class (1 dlc off, 2 list range, 3 table, 4 refused build, 5 depth pass, 6 group without static data, 7 lit group, 8 room, 9 walker grange refuses, 10 matrix id) */
unsigned dnr_c[16];
int dnr(unsigned k) { dnr_c[k]++; return -1; }
void pm_gbi_dnr_take(unsigned* o, unsigned n) { for (unsigned i = 0; i < n && i < 16u; i++) { o[i] = dnr_c[i]; dnr_c[i] = 0; } }
/* FFOG (diagnostic, switch ffog, no effect on the draw): for the entry of list lv under combined, the groups the box test removes (culled) and those
 * of them with a corner inside the five clip planes that dlc_box_out tests (x +- w, y +- w, z - w <= 0, w > 0). A box test that is exact removes none
 * of those (box_plane_out removes a group only when every corner is outside one plane). ons > 0 is a wrong cull of an on-screen group. Mono only. */
int pm_dlc_ons_note(const void* lv, unsigned* culled, unsigned* ons) {
    const uint32_t* l = (const uint32_t*)lv; /* DEL5A */
    *culled = 0; *ons = 0;
    if (!dlc_on || !is_host((u32)(uintptr_t)l) || (u32)l - (u32)gMapShapeData >= 0x40000u || ((u32)l & 7) || dlc_seen_gen != pm_dlc_gen) return -1;
    DlcEnt* e = dlc_find(l);
    if (!e || e->gen != pm_dlc_gen || e->refused || e->ngrp > 64u) return -1;
    const float(*m)[4] = combined;
    for (unsigned k = 0; k < e->ngrp; k++) {
        const DlcGrp* g = &e->grp[k];
        if (!dlc_box_out(g, m)) continue;
        (*culled)++;
        for (int i = 0; i < 8; i++) {
            float x = (i & 1) ? (float)g->hi[0] : (float)g->lo[0], y = (i & 2) ? (float)g->hi[1] : (float)g->lo[1], z = (i & 4) ? (float)g->hi[2] : (float)g->lo[2];
            float cx = m[0][0] * x + m[1][0] * y + m[2][0] * z + m[3][0];
            float cy = m[0][1] * x + m[1][1] * y + m[2][1] * z + m[3][1];
            float cz = m[0][2] * x + m[1][2] * y + m[2][2] * z + m[3][2];
            float cw = m[0][3] * x + m[1][3] * y + m[2][3] * z + m[3][3];
            if (cw > 0.f && cx <= cw && cx >= -cw && cy <= cw && cy >= -cw && cz <= cw) { (*ons)++; break; }
        }
    }
    return 0;
}
uint64_t pm_dlc_vm; int pm_dlc_vm_ok;
int pm_dlc_vis_mask(const void* lv, uint64_t* out, uint32_t oml, uint32_t omh) {
    const uint32_t* l = (const uint32_t*)lv; /* DEL5A */
    if (!dlc_on) return -1;
    if (!is_host((u32)(uintptr_t)l)) { *out = 0; return 0; } /* as pm_dlc_native_ranges: no draw */
    if ((u32)l - (u32)gMapShapeData >= 0x40000u || ((u32)l & 7) || dlc_seen_gen != pm_dlc_gen) return -1;
    DlcEnt* e = dlc_find(l);
    if (!e || e->gen != pm_dlc_gen || e->refused || e->ngrp > 64u || nd_img_role_m(0, oml, omh) == ROLE_DEPTH) return -1;
    const float(*m)[4] = combined;
    uint64_t vm = 0;
    const int wzd = PMDL("wzcull"); /* FFOG: the cache-hit cull (model_vis_same) also counts (dlc_wz_note) */
    for (unsigned k = 0; k < e->ngrp; k++) {
        const int wzc = dlc_out_view(&e->grp[k]);
        if (wzd) dlc_wz_note(&e->grp[k], m, wzc);
        if (!wzc) vm |= 1ull << k;
    }
    *out = vm;
    return 0;
}
/* MAPX-2: the entry geometry bits the groups of a built static list keep (or of the group am masks: every other bit is set by the list before a
 * triangle). -1 when the list has no current entry (the model key then keeps the whole geometry word). */
int pm_dlc_geom_keep(const void* lv, uint32_t* keep) {
    const uint32_t* l = (const uint32_t*)lv; /* DEL5A */
    if (!dlc_on || !is_host((u32)(uintptr_t)l) || (u32)l - (u32)gMapShapeData >= 0x40000u || ((u32)l & 7) || dlc_seen_gen != pm_dlc_gen) return -1;
    DlcEnt* e = dlc_find(l);
    if (!e || e->gen != pm_dlc_gen || e->refused) return -1;
    uint32_t k = 0;
    for (unsigned g = 0; g < e->ngrp; g++) k |= e->grp[g].am;
    *keep = k;
    return 0;
}
int pm_dlc_native_ranges(const void* lv, uint32_t entry, NdRng* out, unsigned max, uint32_t oml, uint32_t omh) {
    const uint32_t* l = (const uint32_t*)lv; /* DEL5A */
    pm_dlc_vm_ok = 0;
    if (PMDL("dlchash")) { /* SBKW-M: calls per frame 200 to 211 and the list address of each (first four) */
        unsigned f = pm_frame_count(); static unsigned lf2, c2, n2;
        if (f >= 200u && f <= 211u) {
            if (f != lf2) { if (lf2) pm_log_prof_line("dlcn f%u calls %u", lf2, c2); lf2 = f; c2 = 0; n2 = 0; }
            c2++;
            if (n2 < 4u) { n2++; pm_log_prof_line("dlcn f%u l %08x host %d inmap %d gen %u %u", f, (u32)(uintptr_t)l, is_host((u32)(uintptr_t)l) ? 1 : 0, (u32)(uintptr_t)l - (u32)gMapShapeData < 0x40000u ? 1 : 0, pm_dlc_gen, dlc_on); }
        }
    }
    if (!dlc_on) return dnr(1);
    if (!is_host((u32)(uintptr_t)l)) { pm_dlc_vm = 0; pm_dlc_vm_ok = 1; return 0; } /* rec_dl: a list outside host memory is not run (gbi_cold_bad_next): no draw */
    if ((u32)l - (u32)gMapShapeData >= 0x40000u || ((u32)l & 7)) return dnr(2);
    if (dlc_seen_gen != pm_dlc_gen) { dlc_reset(); dlc_seen_gen = pm_dlc_gen; }
    DlcEnt* e = dlc_find(l);
    if (!e) return dnr(3);
    if (PMDL("dlchash") && e->gen == pm_dlc_gen) sbkw_dlchash(l, e); /* SBKW-M: live Vtx bytes against the bytes of the static copy (frames 200 to 211) */
    if (e->gen != pm_dlc_gen) {
        dlc_free(e);
        e->gen = pm_dlc_gen; e->refused = 0;
        unsigned xt0 = pm_xf.on ? pm_ticks() : 0u;
        int r = nd_sg_build(e, l, nd_mtx_static);
        if (pm_xf.on) { pm_xf.dlc_n++; pm_xf.dlc_t += pm_ticks() - xt0; } /* MAPX-1 */
        e->hash = dlc_hash(l);
        if (r) e->refused = (u8)r;
    }
    if (e->refused) return dnr(4);
    const float(*m)[4] = combined;
    if (nd_img_role_m(0, oml, omh) == ROLE_DEPTH) return dnr(5); /* gv_state_why: the z mark pass (fallback) */
    const int wzd = PMDL("wzcull"); /* FFOG: the diagnostic counts of the box test (dlc_wz_note) */
    const int lit_ok = gv_lit_ok(), fog_ok = !(fogmix_on && !gv_fog_gpu_ok());
    unsigned n = 0, gmi = GV_NONE;
    int gmi_ready = 0;
    uint64_t vm = 0;
    for (unsigned k = 0; k < e->ngrp; k++) {
        const DlcGrp* g = &e->grp[k];
        const int wzc = dlc_out_view(g);
        if (wzd) dlc_wz_note(g, m, wzc);
        if (wzc) continue;
        if (k < 64u) vm |= 1ull << k;
        const u32 gg = (entry & g->am) | g->om;
        if (!g->sd || !g->nbat || !g->bat_q) return dnr(6);
        if (!nd_rng_geom_ok(gg, (const uint32_t (*)[2])(e->gop + g->goff), e->o.gat + g->goff, g->ng, g->sn, lit_ok, fog_ok)) return dnr(7); /* BEHAVFIX: a lit group is a pm5 draw */
        if (!pm_gpu_gidx_room(3u * g->sn) || !pm_gpu_gv_room(g->nvtx + 3u * g->ntri)) return dnr(8);
        if (!pm_gpu_grange_native_would(m, 3u * g->sn, g->sd)) { int w = pm_gpu_grange_why(m, 3u * g->sn, g->sd); return dnr(w ? 10 + w : 9); } /* S4-1: 11 gv or gpu off, 12 zmark, 13 decal and blend, 14 wide, 15 ring */ /* the walker's grange refuses: the group runs on the ring path (not a static draw) */
        if (!gmi_ready) { gmi = dlc_gmi(); gmi_ready = 1; }
        if (gmi == GV_NONE) return dnr(10);
        unsigned t = 0, go = 0;
        u32 geom_at = gg;
        for (unsigned b = 0; b < g->nbat; b++) {
            while (go < g->bat_q[b]) { const u32* op = e->gop[g->goff + go]; geom_at = (geom_at & op[0]) | op[1]; go++; }
            unsigned end = g->ends[b];
            if (end > t) {
                /* the walker's dlc_seg: G_CULL_BOTH drops the triangles (no draw) */
                if ((geom_at & G_CULL_BOTH) == G_CULL_BOTH) { t = end; continue; }
                if (n >= max) return -2;
                out[n].sd = g->sd + 3u * t; out[n].nidx = 3u * (end - t); out[n].geom = geom_at; n++;
                t = end;
            }
        }
    }
    pm_dlc_vm = vm; pm_dlc_vm_ok = e->ngrp <= 64u;
    return (int)n;
}

/* DOORHITCH: build the compiled list of a model before its first draw (pm_xfer.c: the hidden models of a new map, under the covered frames of
 * the load). The same build as nd_sg_try's; 1 when it built. Cold: once per list and map. */
__attribute__((cold, noinline)) int pm_dlc_prebuild(const void* lv, int stat) {
    const uint32_t* l = (const uint32_t*)lv; /* DEL5A */
    if (!dlc_on || !is_host((u32)(uintptr_t)l) || (u32)l - (u32)gMapShapeData >= 0x40000u || ((u32)l & 7)) return 0;
    if (dlc_seen_gen != pm_dlc_gen) { dlc_reset(); dlc_seen_gen = pm_dlc_gen; }
    DlcEnt* e = dlc_find(l);
    if (!e || e->gen == pm_dlc_gen) return 0;
    dlc_free(e);
    e->gen = pm_dlc_gen; e->refused = 0;
    unsigned xt0 = pm_xf.on ? pm_ticks() : 0u;
    int r = nd_sg_build(e, l, stat);
    if (pm_xf.on) { pm_xf.dlc_n++; pm_xf.dlc_t += pm_ticks() - xt0; } /* MAPX-1 */
    e->hash = dlc_hash(l);
    dlc_c.compile++;
    if (r) { e->refused = (u8)r; dlc_c.refused[r < DLR_N ? r : DLR_LONG]++; }
    return 1;
}
/* FFOG (diagnostic, switch wzcull): per group of a list in view, the clip w range of its box corners under combined, and whether the cull box test
 * removed it. A group that straddles w = 0 (wmin < 0 < wmax) is the case of a floor triangle with a vertex behind the eye (pm5 fog, cull planes).
 * One line per 60 frames: groups in view, straddling, culled, culled while straddling, the lowest corner w. */
static __attribute__((cold, noinline)) void dlc_wz_note(const DlcGrp* g, const float (*m)[4], int culled) {
    static unsigned f_, n_, s_, c_, cs_; static float wmin_ = 1e30f;
    float wmin = 1e30f, wmax = -1e30f;
    for (int i = 0; i < 8; i++) {
        float x = (i & 1) ? (float)g->hi[0] : (float)g->lo[0], y = (i & 2) ? (float)g->hi[1] : (float)g->lo[1], z = (i & 4) ? (float)g->hi[2] : (float)g->lo[2];
        float w = m[0][3] * x + m[1][3] * y + m[2][3] * z + m[3][3];
        if (w < wmin) wmin = w;
        if (w > wmax) wmax = w;
    }
    unsigned f = pm_frame_count();
    if (f != f_) {
        if (f_ && f % 60u < 3u) { pm_log_prof_line("dlcwz f%u grp %u str %u cul %u culstr %u wmin %.2f", f, n_, s_, c_, cs_, (double)wmin_); n_ = s_ = c_ = cs_ = 0; wmin_ = 1e30f; }
        f_ = f;
    }
    n_++;
    if (wmin < wmax && wmin < 0.f && wmax > 0.f) { s_++; if (culled) cs_++; }
    if (culled) c_++;
    if (wmin < wmin_) wmin_ = wmin;
}
/* HC8 step 5: the build of a list entry (first use of the list in this map generation) and the fallback arm of a group are cold. */
static void __attribute__((noinline, cold)) dlc_try_slow(DlcEnt* e, const uint32_t* l) {
    dlc_free(e);
    e->gen = pm_dlc_gen; e->refused = 0;
    unsigned xt0 = pm_xf.on ? pm_ticks() : 0u;
    int r = nd_sg_build(e, l, nd_mtx_static);
    if (pm_xf.on) { pm_xf.dlc_n++; pm_xf.dlc_t += pm_ticks() - xt0; } /* MAPX-1 */
    e->hash = dlc_hash(l);
    dlc_c.compile++;
    if (r) { e->refused = (u8)r; dlc_c.refused[r < DLR_N ? r : DLR_LONG]++; }
}
static void __attribute__((noinline, cold)) dlc_group_slow(const uint32_t* l, const DlcGrp* g, int why) {
    if (why == 2) dlc_c.i_lit++; else if (why == 3) dlc_c.i_ring++; else if (why == 4) dlc_c.i_mat++;
    dlc_depth++;
    PM_WALK_OWN(); gv_epoch++; dlc_on = 1; gp_prev_op = -1; sr_ok = 0; pm_walk_side++; /* NATFB: the list start of nd_nr_list keep 0 */
    nd_geo_units(l + 2u * g->op0, g->op1 - g->op0); /* NATFB */
    pm_walk_side--; gv_streak_flush(); tex_streak_flush(); /* NATFB: its list end */
    dlc_depth--;
}
int nd_sg_try(const void* lv) {
    const uint32_t* l = (const uint32_t*)lv; /* DEL5A: the unit pairs of the shape list */
    if ((u32)l - (u32)gMapShapeData >= 0x40000u || ((u32)l & 7)) return 0;
    if (dlc_seen_gen != pm_dlc_gen) { dlc_reset(); dlc_seen_gen = pm_dlc_gen; }
    DlcEnt* e = dlc_find(l);
    if (!e) return 0;
    if (e->gen != pm_dlc_gen) dlc_try_slow(e, l);
    else dlc_c.hit++;
    if (e->refused) return 0;
    const float(*m)[4] = combined;
    u32 entry = nd_gs->geom;
    unsigned gmi = GV_NONE;
    int gmi_ready = 0, skipped_last = 0, skipped_any = 0;
    dlc_c.lists++;
    dlc_c.opsrep += e->nops;
    const int wzd = PMDL("wzcull"); /* FFOG: the diagnostic counts of the box test (dlc_wz_note) */
    if (e->ngrp) { __builtin_prefetch(e->grp); __builtin_prefetch(e->gop); }
    for (unsigned k = 0; k < e->ngrp; k++) {
        const DlcGrp* g = &e->grp[k];
        if (k + 1 < e->ngrp) { __builtin_prefetch(g + 1); __builtin_prefetch(g[1].sd); }
        dlc_c.grp++;
        if (pm_ph_cen) sp0_grp++;
        const int wzc = dlc_out_view(g);
        if (wzd) dlc_wz_note(g, m, wzc);
        if (wzc) {
            tri_since_vtx = g->tsv_exit;
            skipped_last = skipped_any = 1;
            dlc_c.skip++;
            if (pm_ph_cen) sp0_skip++;
            continue;
        }
        skipped_last = 0;
        u32 gg = (entry & g->am) | g->om;
        int why = 0;
        int lit = 0; /* GV5: a lit group is replayed from the static area (the GPU lights it) or runs through the interpreter */
        if (!why) {
            u32 x = gg;
            lit = (x & G_LIGHTING) != 0;
            for (unsigned q = 0; q < g->ng; q++) { x = (x & e->gop[g->goff + q][0]) | e->gop[g->goff + q][1]; if (x & G_LIGHTING) lit = 1; }
            if (lit && !(g->sd && gv_lit_ok())) why = 2;
        }
        if (!why && !pm_gpu_gv_room(g->nvtx + 3u * g->ntri)) why = 3;
        if (!why) {
            if (lit) gmi = gv_matrix_id(1); /* the normal matrix is part of the entry */
            else if (!gmi_ready) { gmi = dlc_gmi(); gmi_ready = 1; }
            if (gmi == GV_NONE) why = 4;
        }
        dlc_set_geom(gg);
        if (!why && g->sd && dlc_static_group(e, g, gmi, gg)) {
            dlc_c.replay++; dlc_c.srep++; dlc_c.tri += g->ntri;
            tri_since_vtx = g->tsv_exit;
            skipped_last = skipped_any = 1;
            continue;
        }
        if (!why && lit) why = 2; /* the static group was not taken */
        if (why) { dlc_group_slow(l, g, why); continue; }
        dlc_c.replay++; dlc_c.tri += g->ntri;
        dlc_run_group(l, g, gmi);
    }
    dlc_set_geom((entry & e->exit_am) | e->exit_om);
    if (skipped_last) memset(vert_live, 0, sizeof vert_live);
    if (skipped_any) dlc_dirty = 1;
    return 1;
}

/* S6-2c-2, S6-2c-3: entity model lists from the static pools. The record G_PM_ENT with G_PM_ENT_DRAW (entity_model.c) sits right before the model G_DL. The list is compiled once per
 * key (list address, vertex segment base): nd_ent_segments cuts it at its state ops, nd_ent_strip leaves the vertex loads and triangles, nd_dlc_compile copies them into the static
 * vertex and index pools (the area of the map shape groups, reset with pm_dlc_gen). The draw runs the state ops of each segment in place on the walker (same words, same order), then
 * draws the segment triangles from the pool with dlc_seg: the walker state at the segment is the state of the draw, no second copy of it. A segment the static path refuses
 * (lit, fog without GPU fog, zmark, decal with blend, ring full) runs its old words (the vertex loads before it, then its own ops). Content (the list words and the vertex span of a
 * vertex array) is hashed once per frame and key; a change recompiles, 4 changes make the key dynamic (walker). entcheck: compile and compare, the walker draws the old words. */
EntKey* ent_tab[ENT_TAB];
NdEntSeg ent_sbuf[ENT_SEGMAX];
/* S6-5: the list with the nested lists inlined. 0: a nested target is not host memory, too deep or too long. */
NdW2 ent_flat_buf[ND_DLC_MAXOPS + 1];

__attribute__((cold, noinline)) void dlc_report(void) {
    pm_log_hw("dlc2 f%d tri %u opsrep %u | hashbad %u exitbad %u missing %u slotfix %u ringfail %u ents %u | static grp %u tri %u fail %u full %u batch %u kb %u skip %u grp %u xgrp %u", rm_frame, dlc_c.tri, dlc_c.opsrep, dlc_c.hashbad, dlc_c.exitbad, dlc_c.missing, dlc_c.slotfix, dlc_c.ringfail, dlc_nent, dlc_c.srep, dlc_c.stri, dlc_c.sfail, dlc_c.sfull, dlc_c.batch, pm_gpu_gstat_used() / 64u, dlc_c.skip, dlc_c.grp, dlc_c.xgrp);
    memset(&dlc_c, 0, sizeof dlc_c);
}








