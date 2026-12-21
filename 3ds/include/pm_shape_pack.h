/* pm_shape_pack.h: the map pack (SDPACK1). One file per map, <name>.pk in the shape folder (romfs:/shape or sdmc:/3ds/PaperMario/data/shape).
 * It holds the three files of a map that the loaders used to open one by one: the .nds shape, the .seam table and the .dlc static lists.
 * The converter (nd_shape_conv.c) writes it; the device reads it with one read of the whole file (nd_shape.c) and takes each part from memory.
 * Layout, little endian (all words u32):
 *   0  "NDPK"            4  version = 1          8  nds_off      12 nds_len
 *   16 seam_off          20 seam_len             24 dlc_off      28 dlc_len
 *   32 total (= file size)                       36 shape size (= the NDSH size of the nds part)
 *   The header is one page (4 KB). Each part starts on a 4 KB boundary, the bytes between the parts are 0:
 *   nds_off = 4096, seam_off = align(nds_off + nds_len), dlc_off = align(seam_off + seam_len), total = dlc_off + dlc_len.
 * The parts are the bytes of the old files: nds = <name>.nds (NDSH, version 2, reloc list, data), seam = <name>.seam (NDSM), dlc = <name>.dlc (NDDC).
 * The part headers are checked by their readers (nd_shape.c), as before. Pure: no file, no heap, no division. */
#ifndef PM_SHAPE_PACK_H
#define PM_SHAPE_PACK_H

#include <stdint.h>

#define PM_PACK_HDR 4096u
#define PM_PACK_ALIGN_MASK 4095u
#define PM_PACK_VERSION 1u
#define PM_PACK_MAX (8u << 20)  /* a pack larger than this is refused (sanity) */

typedef struct PmPackView {
    const uint8_t* nds; uint32_t nds_len;
    const uint8_t* seam; uint32_t seam_len;
    const uint8_t* dlc; uint32_t dlc_len;
    uint32_t size;      /* the shape size (NDSH) */
} PmPackView;

static inline uint32_t pm_pack_rd32(const uint8_t* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static inline void pm_pack_wr32(uint8_t* p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static inline uint32_t pm_pack_align(uint32_t x) { return (x + PM_PACK_ALIGN_MASK) & ~PM_PACK_ALIGN_MASK; }

/* 1 when b (len bytes) is a pack of this layout: header, part offsets, sizes and the nds part header. v is set on success. */
static inline int pm_pack_parse(const uint8_t* b, uint32_t len, PmPackView* v) {
    uint32_t nds_off, nds_len, seam_off, seam_len, dlc_off, dlc_len, total, size, n_reloc;
    const uint8_t* nds;
    if (len < PM_PACK_HDR || len > PM_PACK_MAX) return 0;
    if (b[0] != 'N' || b[1] != 'D' || b[2] != 'P' || b[3] != 'K') return 0;
    if (pm_pack_rd32(b + 4) != PM_PACK_VERSION) return 0;
    nds_off = pm_pack_rd32(b + 8); nds_len = pm_pack_rd32(b + 12);
    seam_off = pm_pack_rd32(b + 16); seam_len = pm_pack_rd32(b + 20);
    dlc_off = pm_pack_rd32(b + 24); dlc_len = pm_pack_rd32(b + 28);
    total = pm_pack_rd32(b + 32); size = pm_pack_rd32(b + 36);
    if (nds_off != PM_PACK_HDR || nds_len < 16u || nds_len > len || seam_len > len || dlc_len > len) return 0;
    if (seam_off != pm_pack_align(nds_off + nds_len) || dlc_off != pm_pack_align(seam_off + seam_len)) return 0;
    if (total != dlc_off + dlc_len || total != len) return 0;
    nds = b + nds_off;
    if (nds[0] != 'N' || nds[1] != 'D' || nds[2] != 'S' || nds[3] != 'H') return 0;
    if (pm_pack_rd32(nds + 4) != 2u || pm_pack_rd32(nds + 8) != size) return 0;
    n_reloc = pm_pack_rd32(nds + 12);
    if (n_reloc > (nds_len - 16u) / 4u || nds_len - 16u - n_reloc * 4u != size) return 0;
    v->nds = nds; v->nds_len = nds_len;
    v->seam = b + seam_off; v->seam_len = seam_len;
    v->dlc = b + dlc_off; v->dlc_len = dlc_len;
    v->size = size;
    return 1;
}

#endif
