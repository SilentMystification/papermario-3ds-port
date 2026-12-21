/* HC4f1: host shape converter. Runs in build.sh before the device build (host C, no device code).
 *
 * For every asset table entry whose name ends in "_shape" this decodes the Yay0 data of ver/us/baserom.z64
 * and applies the same fix as pm_map.c (fix_shape and its fix_* helpers, find_asset, yay0_decode_raw), but
 * writes each pointer field as a shape offset (target - shape start) and records the field offset in a reloc
 * list. The device loader adds its shape base to every reloc field, so a null pointer (written as 0) is never
 * in the reloc list.
 *
 * Usage: nd_shape_conv <asset_base> <out_dir>
 * Output: <out_dir>/<asset>.nds =
 *   "NDSH" (4 bytes), version u32 = 2 (HC4f3: each list word is its typed unit, ND_X0/ND_X1 of nd_op.h), size u32, n_reloc u32, reloc[n_reloc] u32 (offsets into data),
 *   data[size] (native little endian; pointer fields hold shape offsets).
 * All header words are little endian. Prints "shapeconv maps N bytes B reloc R" on success.
 * Sidecars: <out_dir>/<asset>.seam (the T-point table) and <out_dir>/<asset>.dlc (S7MAP: the compiled static lists, see write_dlc).
 */
#define _FILE_OFFSET_BITS 64 /* readdir of a 32 bit build on a 64 bit inode mount (the docker host mounts) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "ultra64.h"
#include "gbi_custom.h"
#include "nd_op.h"
#include "nd_x.h" /* IMGFX2: ND_X0, ND_X1 */
#include "nd.h"
#include <dirent.h>
#include <setjmp.h>
#include "nd_shape_conv.h"

#define SHAPE_BASE 0x80210000u
#define ASSET_TABLE 0x1E40020u
#define ENTRY_SIZE 28u /* name[16], offset, compressedLength, decompressedLength */

typedef struct NdScW NdScW;

typedef struct ShapeFix {
    NdScW* cw; /* PARCONV: the worker of this map */
    u8* buf;
    u32 size;
    u8* seen;
    u32* reloc;
    u32 n_reloc;
    u32 cap_reloc;
} ShapeFix;

/* PARCONV: one converter worker. It holds all the state of a map conversion (no file-scope state), so two workers can run at once.
 * jb, on: a fault longjmps to jb while on is 1 (die_w). scr: the nd_dlc scratch of the worker. */
struct NdScW {
    jmp_buf jb;
    int on;
    FILE* rom;                      /* the open ROM (run only) */
    u32 rom_len;
    u8* tab;                        /* the asset table bytes (run only) */
    u32 tab_len;
    char (*names)[17];              /* bin mode: the shape names (run only) */
    u32 dlc_secs, dlc_bytes;        /* S7MAP: sections and bytes written to the .dlc files */
    u32 dlc_lists, dlc_refused, dlc_missing, dlc_fullbad, dlc_maxb, dlc_maxl; /* MAPCONV census: lists of the seam tables, refusal sections, lists without a section, env2 compiles that differ from the section, largest .dlc, largest seam table */
    u32 n_nop;                      /* list words G_NOOP, RDPHALF_1/2, SETZIMG: typed as ND_NOP_A */
    unsigned hv_req_v, hv_req_i;
    const u8* hv_base;
    u32 hv_size;
    u32* vk_head;
    u32* vk_next;
    NdDlcScratch* scr;
    u32 maps, total_bytes, total_reloc;
    int ok;                         /* 1 after a run that did not fault */
};

/* A fault leaves the worker with a longjmp to its jb (the console has no exit). */
static void die_w(NdScW* cw, const char* msg, const char* what) {
    fprintf(stderr, "nd_shape_conv: %s%s\n", msg, what ? what : "");
    if (cw && cw->on) longjmp(cw->jb, 1);
    exit(1);
}

static u32 rbe(const u8* p) {
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3];
}

/* Native (little endian) word, as the device writes it. */
static void w32(u8* p, u32 v) {
    p[0] = (u8)(v & 0xff);
    p[1] = (u8)((v >> 8) & 0xff);
    p[2] = (u8)((v >> 16) & 0xff);
    p[3] = (u8)((v >> 24) & 0xff);
}

/* Native (little endian) word read: the pointer fields of s->buf hold shape offsets (w32). */
static u32 le32(const u8* p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static void add_reloc(ShapeFix* s, u32 field_off) {
    if (s->n_reloc == s->cap_reloc) {
        u32 cap = s->cap_reloc ? s->cap_reloc * 2 : 4096;
        u32* r = realloc(s->reloc, cap * sizeof(u32));
        if (!r) die_w(s->cw, "out of memory (reloc list)", NULL);
        s->reloc = r;
        s->cap_reloc = cap;
    }
    s->reloc[s->n_reloc++] = field_off;
}

/* A pointer field: target NULL writes 0 (no reloc); otherwise the shape offset plus a reloc entry. */
static void wptr(ShapeFix* s, u8* field, u8* target) {
    if (!target) {
        w32(field, 0);
        return;
    }
    w32(field, (u32)(target - s->buf));
    add_reloc(s, (u32)(field - s->buf));
}

static u8* in_shape(ShapeFix* s, u32 addr) {
    if (addr < SHAPE_BASE || addr >= SHAPE_BASE + s->size) return NULL;
    return s->buf + (addr - SHAPE_BASE);
}

static int claim(ShapeFix* s, u8* p) {
    u32 i;
    if (!p) return 0;
    i = (u32)(p - s->buf);
    if (i >= s->size || s->seen[i]) return 0;
    s->seen[i] = 1;
    return 1;
}

static void swap_verts(u8* p, int n) {
    int i, k;
    for (i = 0; i < n; i++) {
        for (k = 0; k < 6; k++) {
            u8* h = p + i * 16 + k * 2;
            u8 t = h[0];
            h[0] = h[1];
            h[1] = t;
        }
    }
}

static void swap_mtx(ShapeFix* s, u8* p) {
    int i;
    (void)s;
    for (i = 0; i < 16; i++) {
        u32 v = rbe(p + i * 4);
        w32(p + i * 4, v);
    }
}

static void fix_gfx(ShapeFix* s, u8* dl) {
    int n;
    if (!claim(s, dl)) return;
    for (n = 0; n < 100000; n++) {
        u32 off = (u32)(dl - s->buf);
        u32 w0, w1, op;
        u8* target = NULL;
        if (off + 8 > s->size) return;
        w0 = rbe(dl);
        w1 = rbe(dl + 4);
        op = w0 >> 24;
        if (op == 0x01 || op == 0xDA || op == 0xDE || op == 0xDC) {
            target = in_shape(s, w1);
            if (target) {
                if (op == 0x01) {
                    /* Same as pm_map.c: a G_VTX load swaps each vertex once (seen[] per vertex). */
                    int count = (w0 >> 12) & 0xff;
                    int i;
                    if (count > 64) count = 0;
                    for (i = 0; i < count; i++) {
                        u8* vtx = target + (u32)i * 16u;
                        u32 vi;
                        if ((u32)(vtx - s->buf) + 16u > s->size) break;
                        vi = (u32)(vtx - s->buf);
                        if (s->seen[vi]) continue;
                        s->seen[vi] = 1;
                        swap_verts(vtx, 1);
                    }
                } else if (op == 0xDA) {
                    if (claim(s, target)) swap_mtx(s, target);
                }
            }
        }
        if (ND_OPB(w0) == G_NOOP || ND_OPB(w0) == G_RDPHALF_1 || ND_OPB(w0) == G_RDPHALF_2 || ND_OPB(w0) == G_SETZIMG) s->cw->n_nop++;
        w32(dl, ND_X0(w0, w1)); /* HC4f3: the typed unit (nd_op.h); op stays the raw op for the walk below */
        if (target) wptr(s, dl + 4, target);
        else w32(dl + 4, ND_X1(w0, w1));
        dl += 8;
        if (op == 0xDF) return;
        if (op == 0xDE && target) fix_gfx(s, target);
    }
}

static void fix_props(ShapeFix* s, u8* props, u32 count) {
    u32 i;
    if (!props || count == 0 || count > 256) return;
    if (!claim(s, props)) return;
    for (i = 0; i < count; i++) {
        u8* e = props + i * 12;
        u32 key, fmt, val;
        u8* p = NULL;
        if ((u32)(e - s->buf) + 12 > s->size) return;
        key = rbe(e);
        fmt = rbe(e + 4);
        val = rbe(e + 8);
        if (key == 0x5E || fmt == 2) p = in_shape(s, val);
        w32(e, key);
        w32(e + 4, fmt);
        if (p) wptr(s, e + 8, p);
        else w32(e + 8, val);
    }
}

static void fix_node(ShapeFix* s, u8* node);

static void fix_group(ShapeFix* s, u8* group) {
    u32 mtx, lights, nlights, nchildren, children, i;
    u8* mp;
    u8* lp;
    u8* list;
    if (!claim(s, group)) return;
    if ((u32)(group - s->buf) + 20 > s->size) return;
    mtx = rbe(group);
    lights = rbe(group + 4);
    nlights = rbe(group + 8);
    nchildren = rbe(group + 12);
    children = rbe(group + 16);
    mp = in_shape(s, mtx);
    if (mp && claim(s, mp)) swap_mtx(s, mp);
    lp = in_shape(s, lights);
    list = in_shape(s, children);
    wptr(s, group, mp);
    wptr(s, group + 4, lp);
    w32(group + 8, nlights);
    w32(group + 12, nchildren);
    wptr(s, group + 16, list);
    if (!list || nchildren > 256) return;
    if (!claim(s, list)) return;
    for (i = 0; i < nchildren; i++) {
        u8* slot = list + i * 4;
        u32 child;
        u8* node;
        if ((u32)(slot - s->buf) + 4 > s->size) return;
        child = rbe(slot);
        node = in_shape(s, child);
        wptr(s, slot, node);
        if (node) fix_node(s, node);
    }
}

static void fix_node(ShapeFix* s, u8* node) {
    u32 type, disp, nprop, props, group;
    u8* display;
    u8* dl;
    u8* pp;
    u8* gp;
    u8* disp_out = NULL;
    if (!claim(s, node)) return;
    if ((u32)(node - s->buf) + 20 > s->size) return;
    type = rbe(node);
    disp = rbe(node + 4);
    nprop = rbe(node + 8);
    props = rbe(node + 12);
    group = rbe(node + 16);
    display = in_shape(s, disp);
    if (display && claim(s, display)) {
        u32 dlp = rbe(display);
        dl = in_shape(s, dlp);
        wptr(s, display, dl);
        if (dl) fix_gfx(s, dl);
        disp_out = display;
    }
    pp = in_shape(s, props);
    fix_props(s, pp, nprop);
    gp = in_shape(s, group);
    if (gp) fix_group(s, gp);
    /* Node words are written last, as in pm_map.c. */
    w32(node, type);
    wptr(s, node + 4, disp_out);
    w32(node + 8, nprop);
    wptr(s, node + 12, pp);
    wptr(s, node + 16, gp);
}

/* True when the bytes at p are the string "db" (with its terminator) and stay inside the buffer. */
static int is_db(ShapeFix* s, u8* p) {
    if ((u32)(p - s->buf) + 3 > s->size) return 0;
    return p[0] == 'd' && p[1] == 'b' && p[2] == 0;
}

static void fix_strlist(ShapeFix* s, u8* list) {
    int n;
    if (!list) return;
    for (n = 0; n < 4096; n++) {
        u32 raw;
        u8* str;
        if ((u32)(list - s->buf) + 4 > s->size) return;
        raw = rbe(list);
        str = in_shape(s, raw);
        wptr(s, list, str);
        list += 4;
        if (str && is_db(s, str)) return;
        if (!str) return;
    }
}

/* pm_map.c fix_shape. s->buf holds the decoded big endian shape; s->size is its length. The caller frees s->reloc. */
static void fix_shape(ShapeFix* s) {
    u8* buf = s->buf;
    u32 root, vtx, models, cols, zones;
    u8* rp;
    u8* mp;
    u8* cp;
    u8* zp;
    u8* vp;
    if (s->size < 20) die_w(s->cw, "shape smaller than its 20 byte header", NULL);
    root = rbe(buf);
    vtx = rbe(buf + 4);
    models = rbe(buf + 8);
    cols = rbe(buf + 12);
    zones = rbe(buf + 16);
    rp = in_shape(s, root);
    vp = in_shape(s, vtx);
    mp = in_shape(s, models);
    cp = in_shape(s, cols);
    zp = in_shape(s, zones);
    wptr(s, buf, rp);
    wptr(s, buf + 4, vp);
    wptr(s, buf + 8, mp);
    wptr(s, buf + 12, cp);
    wptr(s, buf + 16, zp);
    fix_strlist(s, mp);
    fix_strlist(s, cp);
    fix_strlist(s, zp);
    if (rp) fix_node(s, rp);
}

/* find_asset (pm_map.c): the table is resident ROM, read big endian. Returns 0 when the name is not there. */
static int find_asset(const u8* tab, u32 tab_len, const char* name, u32* rom_off, u32* comp_len, u32* dec_len) {
    u32 i, n = tab_len / ENTRY_SIZE;
    for (i = 0; i < n; i++) {
        const u8* e = tab + i * ENTRY_SIZE;
        if (strncmp((const char*)e, name, 0x10) == 0 && strlen(name) < 16) {
            *rom_off = ASSET_TABLE + rbe(e + 0x10);
            *comp_len = rbe(e + 0x14);
            *dec_len = rbe(e + 0x18);
            return 1;
        }
    }
    return 0;
}

/* yay0_decode_raw (pm_map.c). Returns 1 on success. */
static int yay0_decode_raw(const u8* src, u32 src_len, u8* dst, u32 dst_len) {
    u32 dec_size, link, count, src_pos, dst_pos, bits, mask;
    if (src_len < 16 || src[0] != 'Y' || src[1] != 'a' || src[2] != 'y' || src[3] != '0') return 0;
    dec_size = rbe(src + 4);
    link = rbe(src + 8);
    count = rbe(src + 12);
    if (dec_size != dst_len || link >= src_len || count >= src_len) return 0;
    src_pos = 16;
    dst_pos = 0;
    bits = 0;
    mask = 0;
    while (dst_pos < dec_size) {
        u32 dist, n, from;
        if (mask == 0) {
            if (src_pos + 4 > src_len) return 0;
            bits = rbe(src + src_pos);
            src_pos += 4;
            mask = 0x80000000u;
        }
        if (bits & mask) {
            if (count >= src_len) return 0;
            dst[dst_pos++] = src[count++];
        } else {
            u32 pair;
            if (link + 2 > src_len) return 0;
            pair = ((u32)src[link] << 8) | src[link + 1];
            link += 2;
            dist = pair & 0xFFFu;
            n = pair >> 12;
            if (n == 0) {
                if (count >= src_len) return 0;
                n = src[count++] + 0x12;
            } else {
                n += 2;
            }
            if (dist > dst_pos) return 0;
            from = dst_pos - dist;
            while (n--) {
                if (dst_pos >= dec_size || from == 0) return 0;
                dst[dst_pos++] = dst[from - 1];
                from++;
            }
        }
        mask >>= 1;
    }
    return 1;
}

static u8* read_file(NdScW* cw, const char* path, u32* len);
/* pm_decode_asset (pm_map.c) for a Yay0 asset: decode, then fix_shape. Output buffer is returned in s.
 * rom NULL: bin_dir holds the decoded asset <name>.bin (the host test: assets/us/mapfs/geom, the same bytes as the Yay0 decode of the ROM asset).
 * rom: the ROM file; only the compressed bytes of this asset are read. */
static void convert_one(FILE* rom, u32 rom_len, const u8* tab, u32 tab_len, const char* name, ShapeFix* s, const char* bin_dir) {
    u32 rom_off, comp_len, dec_len;
    u8* src;
    if (!rom) {
        char path[4096];
        snprintf(path, sizeof path, "%s/%s.bin", bin_dir, name);
        s->buf = read_file(s->cw, path, &dec_len);
        if (dec_len < 16 || dec_len > 0x200000) die_w(s->cw, "asset size out of range: ", name);
    } else {
        if (!find_asset(tab, tab_len, name, &rom_off, &comp_len, &dec_len)) die_w(s->cw, "asset not in table: ", name);
        if (dec_len < 16 || dec_len > 0x200000 || comp_len > 0x200000) die_w(s->cw, "asset size out of range: ", name);
        if (rom_off + comp_len > rom_len) die_w(s->cw, "asset past end of ROM: ", name);
        if (comp_len < 4) die_w(s->cw, "asset is not Yay0: ", name);
        src = malloc(comp_len);
        s->buf = malloc(dec_len);
        if (!src || !s->buf) die_w(s->cw, "out of memory (asset)", NULL);
        if (fseek(rom, (long)rom_off, SEEK_SET) != 0 || fread(src, 1, comp_len, rom) != comp_len) die_w(s->cw, "ROM read failed: ", name);
        if (src[0] != 'Y') die_w(s->cw, "asset is not Yay0: ", name);
        if (!yay0_decode_raw(src, comp_len, s->buf, dec_len)) die_w(s->cw, "Yay0 decode failed: ", name);
        free(src);
    }
    s->size = dec_len;
    s->seen = calloc(dec_len, 1);
    s->reloc = NULL;
    s->n_reloc = 0;
    s->cap_reloc = 0;
    if (!s->seen) die_w(s->cw, "out of memory (seen map)", NULL);
    fix_shape(s);
    free(s->seen); /* fix_shape only: the seen map is not used after it (the seam and dlc passes read the shape) */
    s->seen = NULL;
}

static u8* read_file(NdScW* cw, const char* path, u32* len) {
    FILE* f = fopen(path, "rb");
    long n;
    u8* b;
    if (!f) die_w(cw, "cannot open ", path);
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0) die_w(cw, "empty file ", path);
    b = malloc((size_t)n);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) die_w(cw, "read failed ", path);
    fclose(f);
    *len = (u32)n;
    return b;
}

/* SEAMHOST: the T-point table of this shape, built here on the host by nd_seam_build (the same code the console ran at each
 * map load). Written as <dir>/<name>.seam: "NDSM", version u32 = 1, shape size u32 (the key against its .nds), r u32 (the
 * nd_seam_build result, 0 ok), nlist u32, ntp u32, the 12 NdSeamTab stats in struct order, list[nlist] (NdSeamList, addr as the
 * offset in the shape file), tp[ntp] (NdTp). Little endian: the struct records are copied as the device lays them out. */
_Static_assert(sizeof(NdSeamList) == 24 && sizeof(NdTp) == 10, "NdSeamList or NdTp layout changed");
/* S7MAP: the compiled static lists of this shape, built here by nd_dlc_compile (the code the console ran at the first draw of each list)
 * with the seam table of write_seam: one result per (list, variant). Variant 1 compiles with the T points of the list, variant 0 without. A list
 * with no points has variant 0 only, a list with points of class 0 or 1 has variant 1 only (the run-time use_tp rule of nd_shape.c nd_sg_build),
 * a list of class 2 with points has both (stat 0 and stat 1). A list the compiler refuses has no section (the console compiles it as before).
 * Output <dir>/<name>.dlc, little endian (version 2: the vertices are runs into the shape data, the indices are 7 bit fields, the derived fields are left out):
 *   "NDDC", version u32 = 2, shape size u32 (the key against the .nds), nsec u32,
 *   index[nsec + 1]: key u32 (list offset in the shape file | variant, the list offset is a multiple of 8), file offset u32 of the section. The last entry
 *   has key 0xffffffff and the file size as offset: the size of section k is off[k + 1] - off[k]. Then the sections. A section:
 *   am0, om0 u32; nops, ngrp, ngop, nrun, nlit, nins, dav, dai u16 (dav: the pool vertices the compile asks for minus nvtx, dai: the pool
 *   triangles minus ntri); grp[ngrp] (NDG_GRP bytes); gop[ngop] (u32 and-mask, u32 or-value); gat[ngop] u16; run[nrun] u32; lit[nlit] (14 bytes: a Vtx
 *   without its flag word); idx[nidx] 7 bit fields, first field in the low bits of the first byte, the last byte padded with 0 bits.
 *   A group: lo[3], hi[3] i16 at 0, 6; nvtx u8 at 12; ntri, ng u16 at 13, 15; tsv_exit u8 at 17; op0 u16 at 18.
 *   am0, om0 are the am and om of the first group (exit_am, exit_om when ngrp is 0). The reader derives, and this writer checks: nvtx (the sum of the group
 *   nvtx), nidx (3 * the sum of the group ntri), the group vbase, ibase, gbase (running sums of nvtx, 3 * ntri, ng), the group op1 (the op0 of the next
 *   group, nops - 1 for the last), the am and om of each group and the exit state (am0, om0 folded through the gop of all groups in order:
 *   am &= gop and, om = (om & gop and) | gop or). A run: (shape offset >> 2) << 8 | count, count 1..255: the next count pool vertices are the shape Vtx
 *   from that offset with the flag word (bytes 6, 7) 0; shape offset field 0xffffff: the next count pool vertices are taken in order from lit (the vertices
 *   nd_dlc_compile made itself or that match no shape vertex; their flag word is 0; nlit is the sum of these counts). An index is the vertex number
 *   minus the group vbase (the compile gives each group at most 117 vertices). */
#define NDG_GRP 20u
static const void* hv_vtx(void* ctx, uint32_t w1, unsigned n) {
    NdScW* cw = (NdScW*)ctx;
    if (!n || n > 64 || w1 < (u32)(uintptr_t)cw->hv_base || w1 - (u32)(uintptr_t)cw->hv_base + 16u * n > cw->hv_size) return NULL;
    return (const void*)(uintptr_t)w1;
}
static uint8_t* hv_valloc(void* ctx, unsigned n, unsigned* first) {
    NdScW* cw = (NdScW*)ctx; cw->hv_req_v = n; *first = 0; return (uint8_t*)malloc(n * 16u); }
static uint16_t* hv_ialloc(void* ctx, unsigned n) {
    NdScW* cw = (NdScW*)ctx; cw->hv_req_i = n; return (uint16_t*)malloc(n * 2u); }
static void w16(u8* p, u32 v) { p[0] = (u8)v; p[1] = (u8)(v >> 8); }
static u32 put32(u8* b, u32 pos, u32 v) { w32(b + pos, v); return pos + 4; }
typedef struct { u32 list, var, off, size; } DlcIdx;
static void w16b(NdScW* cw, u8* p, u32 v) { if (v > 0xffffu) die_w(cw, "dlc field over 16 bits", NULL); p[0] = (u8)v; p[1] = (u8)(v >> 8); }
/* the shape Vtx with the flag word cleared, as the compile copies them: hash of the 16 masked bytes over every 4 byte aligned offset */
static u32 vk_hash(const u8* v) {
    u32 h = 2166136261u, i;
    for (i = 0; i < 16; i++) h = (h ^ (i == 6 || i == 7 ? 0u : v[i])) * 16777619u;
    return h ^ (h >> 15);
}
static int vk_same(const u8* a, const u8* b) { return memcmp(a, b, 6) == 0 && memcmp(a + 8, b + 8, 8) == 0; }
/* VK_BITS: the vertex dedup table has 2^VK_BITS heads (4 bytes each). 13 keeps the table at 32 KB on the console; the matches are exact,
 * so the output does not depend on it (shapevk.sh compares 17 and 13). */
#ifndef ND_SC_VK_BITS
#define ND_SC_VK_BITS 13
#endif
#define VK_BITS ((u32)ND_SC_VK_BITS)
static void vk_build(NdScW* cw, const u8* buf, u32 size) {
    u32 o;
    free(cw->vk_head); free(cw->vk_next);
    cw->vk_head = (u32*)malloc((1u << VK_BITS) * 4u);
    cw->vk_next = (u32*)malloc((size / 4u + 1u) * 4u);
    if (!cw->vk_head || !cw->vk_next) die_w(cw, "out of memory (dlc vtx hash)", NULL);
    memset(cw->vk_head, 0xff, (1u << VK_BITS) * 4u);
    for (o = 0; o + 16u <= size; o += 4u) {
        u32 h = vk_hash(buf + o) & ((1u << VK_BITS) - 1u);
        cw->vk_next[o / 4u] = cw->vk_head[h];
        cw->vk_head[h] = o;
    }
}
/* the longest run of pool vertices v[0..n) that equal consecutive shape Vtx; returns the count (0 = none), *off the shape offset */
static u32 vk_run(NdScW* cw, const u8* buf, u32 size, const u8* v, u32 n, u32* off) {
    u32 best = 0, c;
    for (c = cw->vk_head[vk_hash(v) & ((1u << VK_BITS) - 1u)]; c != 0xffffffffu; c = cw->vk_next[c / 4u]) {
        u32 len = 0;
        if (!vk_same(buf + c, v)) continue;
        while (len < n && len < 255u && c + 16u * (len + 1u) <= size && !v[16u * len + 6] && !v[16u * len + 7] && vk_same(buf + c + 16u * len, v + 16u * len)) len++;
        if (len > best) { best = len; *off = c; }
    }
    return best;
}
static void write_dlc(NdScW* cw, const NdSeamTab* t, const u8* buf, u32 size, u32 base, const char* dir, const char* name) {
    static uint32_t words[2 * (ND_DLC_MAXOPS + 1)];
    DlcIdx* ix = (DlcIdx*)malloc((t->nlist * 2u + 1u) * sizeof(DlcIdx));
    u8** secs = (u8**)malloc((t->nlist * 2u + 1u) * sizeof(u8*));
    u32 nsec = 0, k, v, foff, i, j;
    char out[4096];
    FILE* f;
    u8 hdr[16];
    if (!ix || !secs) die_w(cw, "out of memory (dlc index)", NULL);
    cw->hv_base = buf; cw->hv_size = size;
    vk_build(cw, buf, size);
    for (k = 0; k < t->nlist; k++) {
        const NdSeamList* sl = &t->list[k];
        u32 off = sl->addr - base;
        unsigned nops;
        int noend;
        cw->dlc_lists++;
        if (off >= size || (off & 7u)) { cw->dlc_missing++; continue; }
        for (nops = 0; nops < ND_DLC_MAXOPS && off + 8u * (nops + 1u) <= size; nops++) {
            const u8* p = buf + off + 8u * nops;
            words[2 * nops] = le32(p); words[2 * nops + 1] = le32(p + 4);
            if ((words[2 * nops] >> 24) == ND_FS_END) break;
        }
        noend = nops >= ND_DLC_MAXOPS || off + 8u * (nops + 1u) > size; /* no end word: the compile refuses it (NDR_LONG) */
        for (v = 0; v < 2; v++) {
            NdObj o;
            NdDlcEnv env;
            u8* sec;
            u32 pos, ssz, nrun = 0, nlit = 0, r;
            int rc;
            u32* rn;
            if (v == 1 && !sl->cnt) continue;
            memset(&env, 0, sizeof env);
            env.vtx_c = hv_vtx; env.valloc_c = hv_valloc; env.ialloc_c = hv_ialloc; env.ctx = cw; env.scr = cw->scr;
            env.tp = v ? t->tp + sl->first : NULL; env.ntp = v ? sl->cnt : 0u;
            cw->hv_req_v = cw->hv_req_i = 0;
            rc = noend ? NDR_LONG : nd_dlc_compile(&o, words, &env);
            if (rc != NDR_OK) { /* a refusal section: ngrp 0xffff, the code in byte 0 */
                sec = (u8*)calloc(1, 24);
                if (!sec) die_w(cw, "out of memory (dlc refusal)", NULL);
                sec[0] = (u8)rc; w16b(cw, sec + 10, 0xffffu);
                ix[nsec].list = off; ix[nsec].var = v; ix[nsec].size = 24; ix[nsec].off = 0;
                secs[nsec++] = sec;
                cw->dlc_refused++;
                continue;
            }
            if (v == 0) { /* the pool full path of the device: the compile without the pools and without T points must give this object */
                NdObj o2;
                NdDlcEnv e2;
                memset(&e2, 0, sizeof e2);
                e2.vtx_c = hv_vtx; e2.ctx = cw; e2.scr = cw->scr;
                int same = nd_dlc_compile(&o2, words, &e2) == NDR_OK;
                if (same) {
                    same = o2.nops == o.nops && o2.exit_am == o.exit_am && o2.exit_om == o.exit_om && o2.ngrp == o.ngrp && o2.ngop == o.ngop && o2.nvtx == o.nvtx && o2.nidx == o.nidx && o2.nins == o.nins;
                    if (same) for (i = 0; i < o.ngrp; i++) if (memcmp(&o.grp[i], &o2.grp[i], sizeof(NdGrp)) != 0) same = 0;
                    if (same && o.ngop) same = memcmp(o.gop, o2.gop, o.ngop * 8u) == 0 && memcmp(o.gat, o2.gat, o.ngop * 2u) == 0;
                    if (same && o.nvtx) same = memcmp(o.vtx, o2.vtx, o.nvtx * 16u) == 0;
                    if (same && o.nidx) same = memcmp(o.idx, o2.idx, o.nidx * 2u) == 0;
                    nd_dlc_free(&o2);
                }
                if (!same) cw->dlc_fullbad++;
            }
            rn = (u32*)malloc((o.nvtx * 2u + 2u) * 4u); /* runs: offset or 0xffffffff, count */
            if (!rn) die_w(cw, "out of memory (dlc runs)", NULL);
            for (r = 0; r < o.nvtx;) {
                u32 so = 0, len = vk_run(cw, buf, size, o.vtx + 16u * r, o.nvtx - r, &so);
                if (len) { rn[2 * nrun] = so; rn[2 * nrun + 1] = len; nrun++; r += len; continue; }
                len = 1;
                while (r + len < o.nvtx && len < 255u) { u32 x; if (vk_run(cw, buf, size, o.vtx + 16u * (r + len), 1, &x)) break; len++; }
                if (nrun && rn[2 * (nrun - 1)] == 0xffffffffu && rn[2 * (nrun - 1) + 1] + len <= 255u) rn[2 * (nrun - 1) + 1] += len;
                else { rn[2 * nrun] = 0xffffffffu; rn[2 * nrun + 1] = len; nrun++; }
                nlit += len; r += len;
            }
            { /* the derived fields */
                u32 sv = 0, si = 0, sg = 0, cam = o.ngrp ? o.grp[0].am : 0, com = o.ngrp ? o.grp[0].om : 0;
                for (i = 0; i < o.ngrp; i++) {
                    const NdGrp* g = &o.grp[i];
                    if (g->vbase != sv || g->ibase != si || g->gbase != sg || g->nvtx > 127u) die_w(cw, "dlc group fields not derivable", NULL);
                    if (g->op1 != (i + 1u < o.ngrp ? o.grp[i + 1u].op0 : o.nops - 1u)) die_w(cw, "dlc group op1 not derivable", NULL);
                    if (g->am != cam || g->om != com) die_w(cw, "dlc group am om not derivable", NULL);
                    for (j = 0; j < g->ng; j++) { cam &= o.gop[g->gbase + j][0]; com = (com & o.gop[g->gbase + j][0]) | o.gop[g->gbase + j][1]; }
                    sv += g->nvtx; si += 3u * g->ntri; sg += g->ng;
                }
                if (o.ngrp && (cam != o.exit_am || com != o.exit_om)) die_w(cw, "dlc exit state not derivable", NULL);
                if (sv != o.nvtx || si != o.nidx || sg != o.ngop || cw->hv_req_v < o.nvtx || cw->hv_req_i < o.nidx || (cw->hv_req_i - o.nidx) % 3u) die_w(cw, "dlc section fields not derivable", NULL);
            }
            ssz = 24u + o.ngrp * NDG_GRP + o.ngop * 10u + nrun * 4u + nlit * 14u + (o.nidx * 7u + 7u) / 8u;
            sec = (u8*)calloc(1, ssz);
            if (!sec) die_w(cw, "out of memory (dlc section)", NULL);
            pos = 0;
            pos = put32(sec, pos, o.ngrp ? o.grp[0].am : o.exit_am); pos = put32(sec, pos, o.ngrp ? o.grp[0].om : o.exit_om);
            w16b(cw, sec + pos, o.nops); w16b(cw, sec + pos + 2, o.ngrp); w16b(cw, sec + pos + 4, o.ngop); w16b(cw, sec + pos + 6, nrun); w16b(cw, sec + pos + 8, nlit);
            w16b(cw, sec + pos + 10, o.nins); w16b(cw, sec + pos + 12, cw->hv_req_v - o.nvtx); w16b(cw, sec + pos + 14, (cw->hv_req_i - o.nidx) / 3u);
            pos += 16;
            for (i = 0; i < o.ngrp; i++) {
                const NdGrp* g = &o.grp[i];
                u8* q = sec + pos;
                for (j = 0; j < 3; j++) { w16(q + 2 * j, (u32)(uint16_t)g->lo[j]); w16(q + 6 + 2 * j, (u32)(uint16_t)g->hi[j]); }
                q[12] = (u8)g->nvtx; w16(q + 13, g->ntri); w16(q + 15, g->ng);
                q[17] = g->tsv_exit;
                w16b(cw, q + 18, g->op0);
                pos += NDG_GRP;
            }
            for (i = 0; i < o.ngop; i++) { w32(sec + pos, o.gop[i][0]); w32(sec + pos + 4, o.gop[i][1]); pos += 8; }
            for (i = 0; i < o.ngop; i++) w16(sec + pos + 2 * i, o.gat[i]);
            pos += 2u * o.ngop;
            for (r = 0; r < nrun; r++) pos = put32(sec, pos, rn[2 * r] == 0xffffffffu ? (0xffffffu << 8 | rn[2 * r + 1]) : ((rn[2 * r] >> 2) << 8 | rn[2 * r + 1]));
            for (r = 0, i = 0; r < nrun; i += rn[2 * r + 1], r++)
                if (rn[2 * r] == 0xffffffffu) for (j = 0; j < rn[2 * r + 1]; j++) {
                        const u8* lv = o.vtx + 16u * (i + j);
                        if (lv[6] || lv[7]) die_w(cw, "dlc literal with a flag word", NULL);
                        memcpy(sec + pos, lv, 6); memcpy(sec + pos + 6, lv + 8, 8); pos += 14u;
                    }
            free(rn);
            for (i = 0; i < o.ngrp; i++) {
                const NdGrp* g = &o.grp[i];
                for (j = 0; j < 3u * g->ntri; j++) {
                    u32 rel = o.idx[g->ibase + j] - g->vbase;
                    u32 bp = (g->ibase + j) * 7u;
                    if (rel > 127u) die_w(cw, "dlc index over 7 bits", NULL);
                    sec[pos + bp / 8u] = (u8)(sec[pos + bp / 8u] | (rel << (bp & 7u)));
                    if ((bp & 7u) > 1u) sec[pos + bp / 8u + 1u] = (u8)(sec[pos + bp / 8u + 1u] | (rel >> (8u - (bp & 7u))));
                }
            }
            if (pos + (o.nidx * 7u + 7u) / 8u != ssz) die_w(cw, "dlc section size", NULL);
            ix[nsec].list = off; ix[nsec].var = v; ix[nsec].size = ssz; ix[nsec].off = 0;
            secs[nsec++] = sec;
            free(o.vtx); free(o.idx);
            o.vtx = NULL; o.idx = NULL;
            nd_dlc_free(&o);
        }
    }
    snprintf(out, sizeof out, "%s/%s.dlc", dir, name);
    f = fopen(out, "wb");
    if (!f) die_w(cw, "cannot write ", out);
    memcpy(hdr, "NDDC", 4);
    w32(hdr + 4, 3); w32(hdr + 8, size); w32(hdr + 12, nsec);
    fwrite(hdr, 1, 16, f);
    foff = 16u + (nsec + 1u) * 8u;
    for (k = 0; k < nsec; k++) { ix[k].off = foff; foff += ix[k].size; }
    for (k = 0; k < nsec; k++) {
        u8 e[8];
        w32(e, ix[k].list | ix[k].var); w32(e + 4, ix[k].off);
        fwrite(e, 1, 8, f);
    }
    { u8 e[8]; w32(e, 0xffffffffu); w32(e + 4, foff); fwrite(e, 1, 8, f); }
    for (k = 0; k < nsec; k++) { fwrite(secs[k], 1, ix[k].size, f); free(secs[k]); }
    fclose(f);
    cw->dlc_secs += nsec; cw->dlc_bytes += foff;
    if (foff > cw->dlc_maxb) cw->dlc_maxb = foff;
    if (t->nlist > cw->dlc_maxl) cw->dlc_maxl = t->nlist;
    free(ix); free(secs);
}
static void write_seam(const ShapeFix* s, const char* dir, const char* name) {
    u8* tmp;
    NdSeamTab t;
    u32 base, k, stat[12];
    u8 hdr[4 + 5 * 4 + 12 * 4];
    int r;
    FILE* f;
    char out[4096];
    tmp = malloc(s->size);
    if (!tmp) die_w(s->cw, "out of memory (seam copy)", NULL);
    memcpy(tmp, s->buf, s->size);
    base = (u32)(uintptr_t)tmp;
    for (k = 0; k < s->n_reloc; k++) { /* the device loader adds its shape base to every reloc field */
        u8* field = tmp + s->reloc[k];
        w32(field, le32(field) + base);
    }
    memset(&t, 0, sizeof t);
    r = nd_seam_build(&t, tmp, s->size);
    if (r == 0) write_dlc(s->cw, &t, tmp, s->size, base, dir, name);
    stat[0] = t.tp_all; stat[1] = t.tp_id; stat[2] = t.tp_int; stat[3] = t.tp_mtx; stat[4] = t.skip_ref;
    stat[5] = t.ntri; stat[6] = t.nvert; stat[7] = t.nbedge; stat[8] = t.nl_cls[0]; stat[9] = t.nl_cls[1];
    stat[10] = t.nl_cls[2]; stat[11] = t.far;
    memcpy(hdr, "NDSM", 4);
    w32(hdr + 4, 1);
    w32(hdr + 8, s->size);
    w32(hdr + 12, (u32)r);
    w32(hdr + 16, t.nlist);
    w32(hdr + 20, t.ntp);
    for (k = 0; k < 12; k++) w32(hdr + 24 + k * 4, stat[k]);
    snprintf(out, sizeof out, "%s/%s.seam", dir, name);
    f = fopen(out, "wb");
    if (!f) die_w(s->cw, "cannot write ", out);
    fwrite(hdr, 1, sizeof hdr, f);
    for (k = 0; k < t.nlist; k++) {
        NdSeamList e = t.list[k];
        e.addr -= base;
        fwrite(&e, sizeof e, 1, f);
    }
    if (t.ntp) fwrite(t.tp, sizeof(NdTp), t.ntp, f);
    fclose(f);
    nd_seam_free(&t);
    free(tmp);
}

static int ends_with_shape(const char* name) {
    size_t n = 0;
    while (n < 16 && name[n]) n++;
    return n > 6 && strncmp(name + n - 6, "_shape", 6) == 0;
}

/* PARCONV: one map. Converts <name> and writes <out_dir>/<name>.nds, .seam, .dlc. bin_dir: NULL reads the ROM. */
static void sc_map(NdScW* cw, const char* name, const char* bin_dir, const char* out_dir) {
    ShapeFix s;
    char out[4096];
    FILE* f;
    memset(&s, 0, sizeof s);
    s.cw = cw;
    convert_one(cw->rom, cw->rom_len, cw->tab, cw->tab_len, name, &s, bin_dir);
    snprintf(out, sizeof out, "%s/%s.nds", out_dir, name);
    f = fopen(out, "wb");
    if (!f) die_w(cw, "cannot write ", out);
    {
        u8 hdr[16];
        u8* rb = malloc(s.n_reloc * 4 + 1);
        u32 k;
        memcpy(hdr, "NDSH", 4);
        w32(hdr + 4, 2);
        w32(hdr + 8, s.size);
        w32(hdr + 12, s.n_reloc);
        fwrite(hdr, 1, 16, f);
        for (k = 0; k < s.n_reloc; k++) w32(rb + k * 4, s.reloc[k]);
        fwrite(rb, 1, s.n_reloc * 4, f);
        fwrite(s.buf, 1, s.size, f);
        free(rb);
    }
    fclose(f);
    write_seam(&s, out_dir, name);
    cw->maps++;
    cw->total_bytes += s.size;
    cw->total_reloc += s.n_reloc;
    free(s.reloc);
    free(s.seen);
    free(s.buf);
}

/* nd_shape_conv_run: the library entry (ASSETS S5). rom_path: the ROM file, read at the asset offsets only. st->bin_dir (not NULL): the
 * <name>.bin files of that folder instead of the ROM (host test). out_dir: receives <name>.nds, <name>.seam, <name>.dlc. */
int nd_shape_conv_run(const char* rom_path, const char* out_dir, NdShapeConvStats* st) {
    char path[4096];
    NdScW* cw;
    u32 i, n = 0, total = 0, done = 0, bytes = 0;
    const int bin = st->bin_dir != NULL;
    cw = (NdScW*)calloc(1, sizeof *cw);
    if (!cw) { fprintf(stderr, "nd_shape_conv: out of memory (worker)\n"); return 1; }
    cw->scr = (NdDlcScratch*)malloc(sizeof *cw->scr);
    if (!cw->scr) { free(cw); fprintf(stderr, "nd_shape_conv: out of memory (scratch)\n"); return 1; }
    if (setjmp(cw->jb)) { cw->on = 0; goto cleanup; }
    cw->on = 1;
    if (bin) {
        DIR* d;
        struct dirent* de;
        snprintf(path, sizeof path, "%s", st->bin_dir);
        d = opendir(path);
        if (!d) die_w(cw, "cannot open ", path);
        cw->names = (char(*)[17])calloc(2048, 17);
        if (!cw->names) die_w(cw, "out of memory (names)", NULL);
        n = 0;
        while ((de = readdir(d)) != NULL) {
            size_t l = strlen(de->d_name);
            if (l < 11 || l > 16 + 4 || strcmp(de->d_name + l - 4, ".bin") != 0 || l - 4 > 16 || n >= 2048u) continue;
            memcpy(cw->names[n], de->d_name, l - 4);
            if (ends_with_shape(cw->names[n])) n++; else cw->names[n][0] = 0;
        }
        closedir(d);
        total = n;
    } else {
        cw->rom = fopen(rom_path, "rb");
        if (!cw->rom) die_w(cw, "cannot open ", rom_path);
        fseek(cw->rom, 0, SEEK_END);
        cw->rom_len = (u32)ftell(cw->rom);
        if (ASSET_TABLE + 0x14 > cw->rom_len) die_w(cw, "ROM too small", NULL);
        fseek(cw->rom, ASSET_TABLE + 0x10, SEEK_SET);
        { u8 w4[4]; if (fread(w4, 1, 4, cw->rom) != 4) die_w(cw, "ROM read failed", NULL); bytes = rbe(w4); }
        if (bytes < ENTRY_SIZE || bytes > 0x20000 || ASSET_TABLE + bytes > cw->rom_len) die_w(cw, "bad asset table size", NULL);
        cw->tab = (u8*)malloc(bytes);
        if (!cw->tab) die_w(cw, "out of memory (table)", NULL);
        fseek(cw->rom, ASSET_TABLE, SEEK_SET);
        if (fread(cw->tab, 1, bytes, cw->rom) != bytes) die_w(cw, "ROM read failed (table)", NULL);
        cw->tab_len = bytes;
        n = bytes / ENTRY_SIZE;
        for (i = 0; i < n; i++) {
            char name[17];
            memcpy(name, cw->tab + i * ENTRY_SIZE, 16);
            name[16] = 0;
            if (ends_with_shape(name)) total++;
        }
    }
    for (i = 0; i < n; i++) {
        char name[17];
        if (bin) memcpy(name, cw->names[i], 17);
        else { memcpy(name, cw->tab + i * ENTRY_SIZE, 16); name[16] = 0; }
        if (!ends_with_shape(name)) continue;
        sc_map(cw, name, bin ? path : NULL, out_dir);
        done++;
        if (st->progress) st->progress(st->ctx, done, total);
    }
    st->maps = cw->maps;
    st->bytes = cw->total_bytes;
    st->reloc = cw->total_reloc;
    st->nop = cw->n_nop;
    st->dlc_secs = cw->dlc_secs;
    st->dlc_bytes = cw->dlc_bytes;
    st->dlc_lists = cw->dlc_lists;
    st->dlc_refused = cw->dlc_refused;
    st->dlc_missing = cw->dlc_missing;
    st->dlc_fullbad = cw->dlc_fullbad;
    st->dlc_maxb = cw->dlc_maxb;
    st->dlc_maxl = cw->dlc_maxl;
    cw->on = 0;
    cw->ok = 1;
cleanup:
    cw->on = 0;
    if (cw->rom) fclose(cw->rom);
    free(cw->tab);
    free(cw->names);
    free(cw->scr);
    if (cw->vk_head) free(cw->vk_head);
    if (cw->vk_next) free(cw->vk_next);
    {
        int ok = cw->ok;
        free(cw);
        return ok ? 0 : 1;
    }
}
