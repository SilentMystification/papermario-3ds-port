#include <string.h>
#include <stdio.h>
#include "common.h"
#include "pm_setup.h"
#include "pm_ovl.h"
#include "nu/nusys.h"
#include "model.h"
#include "sprite.h"
#include "camera.h"
#include "game_modes.h"
#include "pm_port.h"
#include "battle/battle.h"
#include "nd_yay0.h"
#include "pm_maplag.h"
#include "pm_modewait.h"

void partner_enable_input(void);
int strcmp(const char* a, const char* b);
unsigned int strlen(const char* s);
char* strncpy(char* d, const char* s, unsigned int n);
void bcopy(const void* src, void* dst, unsigned int n);
void bzero(void* p, unsigned int n);

#define ASSET_TABLE 0x1E40020u

typedef struct AssetEntry {
    char name[16];
    u32 offset;
    u32 compressedLength;
    u32 decompressedLength;
} AssetEntry;

void* pm_decode_asset(const char* name, unsigned* out_size);
/* Real map shapes are up to 157 KB. heaps.c only has 32 KB, so this is the buffer that the real code uses as gMapShapeData. */
u8 pm_shape_buf[0x40000] __asm__("gMapShapeData") __attribute__((aligned(16)));
/* D02: heaps.c has D_80200000 as 16 KB, but the pause menu (0x38000) and file select (0x20000) use it as the hud element aux cache.
 * On the N64 it is the start of the expansion RAM. Here the next symbol is AuHeapBase (audio heap), so the cache overran it. */
u8 pm_hud_aux_cache[0x38000] __asm__("D_80200000") __attribute__((aligned(0x1000)));

/* BUDGET6: the map cache (pm_mapcache.c). The store is heap (McStore is large, not static: the O3DS image margin). Tables: the
 * generated game images pm_map_tab.c (graph) and pm_map_join_tab.c (gAreas index to graph node). The store is used on the game thread;
 * the neighbour hits are decoded by the prefetch thread (pm_prefetch.c) and kept by the game thread at the next map load. */
#include "pm_mapcache.h"
extern const PrGraph pm_map_graph;
extern const uint8_t* const pm_map_kb;
extern const uint16_t pm_join_areas;
extern const uint16_t pm_join_area_first[];
extern const uint16_t pm_join_node[];
unsigned pm_reserve_floor_bytes(void); /* pm_mem.c */
unsigned pm_heap_free_kb(void);        /* pm_mem.c */
void pm_prefetch_nb_post(int n, const unsigned* node, const unsigned* key, const unsigned char* const* src, const unsigned* dec);
void pm_prefetch_nb_wait(void);
int pm_prefetch_nb_count(void);
unsigned char* pm_prefetch_nb_take(int i, unsigned* node, unsigned* key, const unsigned char** src, unsigned* dec, int* ok);
#define PM_NB_N 16
static McStore* pm_mc;
static int mc_cur_node = -1;     /* the map being loaded (graph node), -1 none */
static char mc_cur_hit[24];      /* its hit asset name: "<map id>_hit" */
static unsigned mc_n_hit, mc_n_miss; /* BUDGET7: this load's hit decodes served by the store, and hit decodes run */
static int find_asset(const char* name, u32* rom_off, u32* comp_len, u32* dec_len); /* below */
static u32 mc_key(const char* name) { u32 off, cl, dl; return find_asset(name, &off, &cl, &dl) ? off : 0u; }

static int pm_mc_init(void) {
    u32* bytes;
    u16 i;
    if (pm_mc) return 1;
    pm_mc = malloc(sizeof *pm_mc);
    bytes = malloc(sizeof(u32) * pm_map_graph.n);
    if (!pm_mc || !bytes) { free(pm_mc); pm_mc = NULL; free(bytes); return 0; }
    for (i = 0; i < pm_map_graph.n; i++) bytes[i] = (u32)pm_map_kb[i] << 10;
    if (mc_init(pm_mc, &pm_map_graph, bytes) != PR_OK) { free(pm_mc); pm_mc = NULL; free(bytes); return 0; }
    free(bytes); /* mc_init copies the sizes into the plan */
    return 1;
}
/* gAreas index and map index to the graph node (-1: not a graph node) */
static int pm_mc_node(s32 a, s32 m) {
    s32 first, count;
    if (a < 0 || a >= (s32)pm_join_areas || a >= (s32)ARRAY_COUNT(gAreas) - 1) return -1;
    first = pm_join_area_first[a];
    count = pm_join_area_first[a + 1] - first;
    if (m < 0 || m >= count) return -1;
    return pm_join_node[first + m];
}
/* BUDGET7: 1 when the store holds the graph node of gAreas (a, m) */
static int pm_mc_held_map(s32 a, s32 m) {
    const int nd = pm_mc_node(a, m);
    return pm_mc && nd >= 0 && mc_held(pm_mc, (uint16_t)nd);
}
/* graph node to its gAreas (area, map) (the first entry that names it) */
static int pm_mc_area_map(unsigned node, s32* a_out, s32* m_out) {
    s32 a, j;
    for (a = 0; a < (s32)pm_join_areas; a++) {
        for (j = pm_join_area_first[a]; j < pm_join_area_first[a + 1]; j++) {
            if (pm_join_node[j] == node) { *a_out = a; *m_out = j - pm_join_area_first[a]; return 1; }
        }
    }
    return 0;
}
/* the neighbour hits (the exits of the loaded map, not held) go to the prefetch thread; the first load after keeps them */
static void pm_mc_commit(void) {
    const unsigned char* src;
    unsigned node, key, dec;
    int ok, i, n;
    if (!pm_mc) return;
    pm_prefetch_nb_wait();
    n = pm_prefetch_nb_count();
    for (i = 0; i < n; i++) {
        unsigned char* b = pm_prefetch_nb_take(i, &node, &key, &src, &dec, &ok);
        if (ok && b) mc_put_keyed(pm_mc, (uint16_t)node, b, dec, key);
        free(b);
    }
}
static void pm_mc_plan(int node) {
    uint32_t heap = (pm_heap_free_kb() << 10) + pm_mc->held_bytes; /* held copies are heap too: they count as free for the plan */
    if (mc_plan(pm_mc, (uint16_t)node, heap, pm_reserve_floor_bytes()) != PR_OK) mc_clear(pm_mc); /* must-have does not fit: nothing held */
}
static void pm_mc_post(int node) {
    const unsigned char* src[PM_NB_N];
    unsigned dec[PM_NB_N], nodes[PM_NB_N], keys[PM_NB_N];
    int n = 0;
    unsigned e;
    for (e = pm_map_graph.first[node]; e < pm_map_graph.first[node + 1] && n < PM_NB_N; e++) {
        unsigned nb = pm_map_graph.edge[e];
        s32 a, m;
        char hn[24];
        u32 off, cl, dl;
        if (mc_held(pm_mc, (uint16_t)nb) || !pm_mc_area_map(nb, &a, &m)) continue;
        snprintf(hn, sizeof hn, "%s_hit", gAreas[a].maps[m].id);
        if (!find_asset(hn, &off, &cl, &dl) || !off) continue;
        src[n] = pm_rom_ptr(off, cl);
        dec[n] = dl; nodes[n] = nb; keys[n] = off;
        n++;
    }
    pm_prefetch_nb_post(n, nodes, keys, src, dec);
}
/* BUDGET7: one warn line per map load: hit decodes served by the store (hits), run (misses), neighbour copies held, KB held, plan budget KB */
static void pm_mc_log(void) {
    unsigned i, held = 0;
    if (!pm_mc) return;
    for (i = 0; i < pm_map_graph.n; i++) held += mc_held(pm_mc, (uint16_t)i) ? 1u : 0u;
    pm_log_w("mapcache: hits %u misses %u held %u held_kb %u budget_kb %u",
             mc_n_hit, mc_n_miss, held, (unsigned)(pm_mc->held_bytes >> 10), (unsigned)(pm_mc->budget >> 10));
}

static const void* last_asset_src;
static char last_asset_name[24];
char pm_shape_name[24] = "none"; /* SEAMFIX: the asset name of the shape file in pm_shape_buf */
int pm_maplag_hold; /* MAPLAG (a): fade-in steps left at full cover, armed by each map load (pm_maplag.h) */
static void swap_hit_file(u8* hit, u32 size);
static u32 rbe(const u8* p) {
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3];
}

static void w32(u8* p, u32 v) {
    bcopy(&v, p, 4);
}

static void swap_u32s(void* p, int n) {
    u8* b = p;
    int i;
    for (i = 0; i < n; i++) {
        u32 v = rbe(b + i * 4);
        w32(b + i * 4, v);
    }
}

/* HC4f2: the shape loader. romfs:/shape/<name>.nds is written by nd_shape_conv.c (HC4f1): "NDSH", version u32 = 2,
 * size u32, n_reloc u32, reloc[n_reloc] u32 (offsets into data), data[size]. Pointer fields hold shape offsets, so the
 * loader copies data into buf and adds buf to every reloc field. Returns 0 when the file is missing or does not fit buf. */
/* LAGLOG: the timers of one map change (ticks, pm_ticks). Summed by the core that loads; read by pm_lag_frame at the 30th step.
 * One line per change at the default loglevel (warn): the phases in ms, the total of load_map_by_IDs and the max and mean of the
 * frame time of the first 30 steps after the change (pm_main.c frame_ms). */
unsigned pm_lag_shape_t, pm_lag_dlc_t, pm_lag_pf_t, pm_lag_load_t;
static unsigned lag_left, lag_n; static float lag_max, lag_sum;
unsigned pm_tick_hz(void); /* pm_main.c: the system ticks of a second (SYSCLOCK_ARM11) */
static float lag_ms(unsigned t) { return (float)t * 1000.f / (float)pm_tick_hz(); }
void pm_lag_begin(void) { lag_left = 30; lag_n = 0; lag_max = lag_sum = 0.f; } /* the phase timers run from the previous log: a prefetch at the fade start counts */
void pm_lag_frame(float ms) {
    if (!lag_left) return;
    if (ms > lag_max) lag_max = ms;
    lag_sum += ms; lag_n++;
    if (--lag_left) return;
    pm_log_w("map change ms: load %.1f shape %.1f dlc %.1f prefetch_wait %.1f; first %u steps frame max %.1f mean %.1f",
             lag_ms(pm_lag_load_t), lag_ms(pm_lag_shape_t), lag_ms(pm_lag_dlc_t), lag_ms(pm_lag_pf_t), lag_n, lag_max, lag_n ? lag_sum / (float)lag_n : 0.f);
    pm_lag_shape_t = pm_lag_dlc_t = pm_lag_pf_t = 0;
}
static int shape_load_raw(u8* buf, u32 size, const char* name, u32 base);
static int shape_load_romfs(u8* buf, u32 size, const char* name, u32 base) {
    const unsigned t0 = pm_ticks();
    const int ok = shape_load_raw(buf, size, name, base);
    pm_lag_shape_t += pm_ticks() - t0;
    return ok;
}
static int shape_load_raw(u8* buf, u32 size, const char* name, u32 base) { /* SDREAD: one read of the reloc list, one forward pass over the data, no seek back */
    char path[64];
    u8 hdr[16];
    u32 dsize, n_reloc, k;
    u32* rl = NULL;
    FILE* f;
    snprintf(path, sizeof path, "%s/%s.nds", pm_shape_dir, name);
    f = fopen(path, "rb");
    if (!f) return 0;
    setvbuf(f, NULL, _IOFBF, 0x10000); /* MAPROMFS: the header and the list come from this buffer */
    if (fread(hdr, 1, 16, f) != 16 || memcmp(hdr, "NDSH", 4) != 0) goto bad;
    if (hdr[4] != 2 || hdr[5] || hdr[6] || hdr[7]) goto bad; /* HC4f3: version 2, typed list words */
    dsize = (u32)hdr[8] | ((u32)hdr[9] << 8) | ((u32)hdr[10] << 16) | ((u32)hdr[11] << 24);
    n_reloc = (u32)hdr[12] | ((u32)hdr[13] << 8) | ((u32)hdr[14] << 16) | ((u32)hdr[15] << 24);
    if (dsize != size) goto bad;
    if (n_reloc) { rl = malloc((size_t)n_reloc * 4u); if (!rl) goto bad; }
    if (n_reloc && fread(rl, 4, n_reloc, f) != n_reloc) goto bad; /* the file position is now at the data */
    for (k = 0; k < size; ) { /* AUHITCH: in parts of 256 KB (above the 64 KB buffer: a direct read), with the audio ticks between them */
        const u32 c = size - k < 0x40000u ? size - k : 0x40000u;
        if (fread(buf + k, 1, c, f) != c) goto bad;
        k += c;
        pm_audio_pump();
    }
    fclose(f);
    f = NULL;
    for (k = 0; k < n_reloc; k++) {
        const u32 r = rl[k];
        u32 v;
        if (r > size - 4) goto bad;
        memcpy(&v, buf + r, 4);
        v += base;
        memcpy(buf + r, &v, 4);
    }
    free(rl);
    return 1;
bad:
    if (f) fclose(f);
    free(rl);
    return 0;
}
int pm_shape_load_nds(unsigned char* buf, unsigned size, const char* name) { return shape_load_romfs(buf, size, name, (u32)(unsigned long)pm_shape_buf); } /* MAPROMFS: the prefetch thread loads into a side buffer, relocated for pm_shape_buf */

static int yay0_decode_raw(const u8* src, u32 src_len, u8* dst, u32 dst_len) {
    return nd_yay0_raw(src, src_len, dst, dst_len); /* YAY0FAST: nd_yay0.c */
}

int pm_yay0_raw(const unsigned char* src, unsigned src_len, unsigned char* dst, unsigned dst_len) { return yay0_decode_raw(src, src_len, dst, dst_len); } /* MAPX-4: the core-1 prefetch */
/* PT01: phase and counters around the decoder. */
static int yay0_decode(const u8* src, u32 src_len, u8* dst, u32 dst_len) {
    int r;
    PH_PUSH(PH_YAY0);
    pm_audio_pump(); /* AUHITCH */
    { const unsigned ht0 = pm_ticks(); /* HITCH */
      r = yay0_decode_raw(src, src_len, dst, dst_len);
      pm_hitch_add(HT_YAY0, pm_ticks() - ht0); }
    pm_audio_pump();
    PH_ADD(C_YAYN, 1);
    PH_ADD(C_YAYB, dst_len >> 10);
    PH_POP();
    return r;
}

/* Retail decode_yay0 core, also used by spr_load_sprite. Header fields are big-endian. */
int pm_yay0_decode(const void* src, u32 src_len, void* dst, u32 dst_len) {
    return yay0_decode(src, src_len, dst, dst_len);
}

extern void pm_tex_invalidate(const void* ptr, unsigned size);

/* BUDGET8: the sources of decode_yay0 as mc_src_fill tries (order in pm_mapcache.h) */
typedef struct { const u8* s; u8* dst; u32 dec; u32 bound; u32 mkey; int shp; } SrcCtx;
static int src_store(void* c) { SrcCtx* x = c; return mc_hit_fill(pm_mc, (uint16_t)mc_cur_node, x->mkey, x->dst, x->dec); }
static int src_prefetch(void* c) {
    SrcCtx* x = c;
    extern int pm_prefetch_take(const void* src, void* dst, unsigned dec, const char* nds);
    return pm_prefetch_take(x->s, x->dst, x->dec, x->shp ? pm_shape_name : NULL);
}
static int src_shape(void* c) {
    SrcCtx* x = c;
    if (!shape_load_romfs(x->dst, x->dec, pm_shape_name, (u32)(unsigned long)x->dst)) pm_log_evt("shape load fail %s", pm_shape_name); /* MAPROMFS: no Yay0 decode of a shape */
    return 1;
}
static int src_decode(void* c) { SrcCtx* x = c; return yay0_decode(x->s, x->bound, x->dst, x->dec); }

void decode_yay0(void* src, void* dst) {
    u8* s = src;
    u32 dec, link, count, bound;
    if (!src || !dst) return;
    if (s[0] != 'Y' || s[1] != 'a' || s[2] != 'y' || s[3] != '0') return;
    dec = rbe(s + 4);
    link = rbe(s + 8);
    count = rbe(s + 12);
    /* No source length is passed. The streams are valid, so the decoder reads only what it needs. The old bound
     * (the farther table offset) cut the literal bytes at the end and every decode failed. */
    bound = 0x100000u;
    if (dec > 0x40000u || link < 16u || count < 16u) return;
    { pm_walk_read("decode", pm_walk_stamp()); } /* MTX1: the reader entries only */ /* CORE2-3b: the decode writes RAM that the last walk may have read */
    unsigned xt0 = pm_xf.on ? pm_ticks() : 0u;
    const int shp = dst == (void*)pm_shape_buf;
    const int mch = !shp && mc_cur_node >= 0 && src == last_asset_src && strcmp(last_asset_name, mc_cur_hit) == 0; /* BUDGET6: this map's hit */
    const u32 mkey = mch ? mc_key(mc_cur_hit) : 0u;
    int mc_filled = 0;
    if (shp) { extern char wMapShapeName[]; memcpy(pm_shape_name, src == last_asset_src ? last_asset_name : wMapShapeName, sizeof pm_shape_name); } /* SEAMFIX: the seamfix log line names the shape (world.c calls its own load_asset_by_name, not the wrap) */
    { /* BUDGET8: the store (a held hit), then the core-1 prefetch (MAPX-4), then the shape file or the Yay0 decode: order in mc_src_fill */
        SrcCtx x = { s, (u8*)dst, dec, bound, mkey, shp };
        const int from = mc_src_fill(mch, shp, src_store, src_prefetch, src_shape, src_decode, &x);
        if (from == MC_SRC_FAIL) return;
        if (from == MC_SRC_PREFETCH) pm_xf.yay_pre++;
        mc_filled = from == MC_SRC_STORE; /* BUDGET6: the held copy (pre-swap bytes) replaces the decode; the effects below run as before */
    }
    if (mch && !mc_filled) mc_hit_keep(pm_mc, (uint16_t)mc_cur_node, mkey, dst, dec); /* BUDGET6: pre-swap bytes (decoded or prefetched) kept for the next load of this map */
    if (mch) { if (mc_filled) mc_n_hit++; else mc_n_miss++; } /* BUDGET7: counted per load in pm_mc_log */
    if (pm_xf.on) { pm_xf.yay_n++; pm_xf.yay_b += dec; pm_xf.yay_t += pm_ticks() - xt0; } /* MAPX-1 */
    /* The decode overwrote RAM that cached PICA textures were built from (the background raster and palette sit at one
     * fixed address for every map). The cache keys on address and size, so drop what the decode replaced. */
    pm_tex_invalidate(dst, dec);
    /* ROM data is big-endian. The real loaders read these two kinds of file in place, so convert them here, once. */
    if (shp) {
        { extern unsigned pm_dlc_gen; pm_dlc_gen++; } /* DLC1: the shape file is final now */
        { void pm_walk_drain(const char* why); void pm_dlc_preload(void); const unsigned tdl = pm_ticks(); pm_walk_drain("dlcpre"); pm_dlc_preload(); pm_lag_dlc_t += pm_ticks() - tdl; } /* MAPLAG (b): the seam table and the .dlc file of the new shape load here (logic thread, core 1); the drain first runs the queued shape invalidation (pm_tex.c:1252 bumps pm_dlc_gen on the walker) */
    } else if (src == last_asset_src) {
        u32 n = strlen(last_asset_name);
        if (n > 4 && strcmp(last_asset_name + n - 4, "_hit") == 0) swap_hit_file(dst, dec);
        /* title_data starts with TitleDataStruct (4 big-endian offsets), read in place by state_title_screen.c. Image data stays as is. */
        if (strcmp(last_asset_name, "title_data") == 0) {
            u32* w = dst;
            for (int i = 0; i < 4; i++) w[i] = __builtin_bswap32(w[i]);
        }
    }
    last_asset_src = NULL;
}

static int find_asset(const char* name, u32* rom_off, u32* comp_len, u32* dec_len) {
    AssetEntry first;
    AssetEntry* table;
    u32 bytes, i, n;
    /* HW3: the table is resident ROM. Scan the names in place, no 128 KB copy and no chunked reads per asset. */
    {
        const u8* hdr = pm_rom_ptr(ASSET_TABLE, sizeof(first));
        if (hdr) {
            bytes = rbe(hdr + 0x10);
            const u8* t = (bytes >= sizeof(first) && bytes <= 0x20000) ? pm_rom_ptr(ASSET_TABLE, bytes) : NULL;
            if (t) {
                n = bytes / sizeof(AssetEntry);
                for (i = 0; i < n; i++) {
                    const u8* e = t + i * sizeof(AssetEntry);
                    if (strncmp((const char*)e, name, 0x10) == 0 && strlen(name) < 16) {
                        *rom_off = ASSET_TABLE + rbe(e + 0x10);
                        *comp_len = rbe(e + 0x14);
                        *dec_len = rbe(e + 0x18);
                        return 1;
                    }
                }
                return 0;
            }
        }
    }
    dma_copy((u8*)ASSET_TABLE, (u8*)ASSET_TABLE + sizeof(first), &first);
    bytes = first.offset;
    if (bytes < sizeof(first) || bytes > 0x20000) return 0;
    table = general_heap_malloc(bytes);
    if (!table) return 0;
    dma_copy((u8*)ASSET_TABLE, (u8*)ASSET_TABLE + bytes, table);
    n = bytes / sizeof(AssetEntry);
    for (i = 0; i < n; i++) {
        if (strcmp(table[i].name, name) == 0) {
            *rom_off = ASSET_TABLE + table[i].offset;
            *comp_len = table[i].compressedLength;
            *dec_len = table[i].decompressedLength;
            general_heap_free(table);
            return 1;
        }
    }
    general_heap_free(table);
    return 0;
}

static void swap_u16s(u8* p, int n) {
    int i;
    for (i = 0; i < n; i++) {
        u8 t = p[i * 2];
        p[i * 2] = p[i * 2 + 1];
        p[i * 2 + 1] = t;
    }
}

/* Hit files are big-endian N64 data read in place. Layout follows load_hit_data in collision.c. */
static void swap_hit_section(u8* hit, u32 size, u32 off) {
    u8* h;
    s32 numColliders, numVerts, numBoxes, i;
    u32 collOff, vertOff, boxOff;
    if (!off || off + 0x18 > size) return;
    h = hit + off;
    numColliders = (s16)((h[0] << 8) | h[1]);
    collOff = rbe(h + 4);
    numVerts = (s16)((h[8] << 8) | h[9]);
    vertOff = rbe(h + 0xC);
    numBoxes = (s16)((h[0x10] << 8) | h[0x11]);
    boxOff = rbe(h + 0x14);
    if (collOff + numColliders * 12u > size || vertOff + numVerts * 6u > size || boxOff + numBoxes * 4u > size) return;
    for (i = 0; i < numColliders; i++) {
        u8* c = hit + collOff + i * 12;
        u32 triOff = rbe(c + 8);
        s32 numTris = (s16)((c[6] << 8) | c[7]);
        if (numTris > 0 && triOff + numTris * 4u <= size) swap_u32s(hit + triOff, numTris);
        swap_u16s(c, 4);
        swap_u32s(c + 8, 1);
    }
    swap_u16s(hit + vertOff, numVerts * 3);
    swap_u32s(hit + boxOff, numBoxes);
    swap_u16s(h, 1);
    swap_u32s(h + 4, 1);
    swap_u16s(h + 8, 1);
    swap_u32s(h + 0xC, 1);
    swap_u16s(h + 0x10, 1);
    swap_u32s(h + 0x14, 1);
}

/* The hit file is decoded in place by the real load_map_hit_asset. Swap it once, before the real code reads it. */
static void swap_hit_file(u8* hit, u32 size) {
    u32 collOff = rbe(hit);
    u32 zoneOff = rbe(hit + 4);
    swap_hit_section(hit, size, collOff);
    swap_hit_section(hit, size, zoneOff);
    swap_u32s(hit, 2);
}

/* Records the last asset the real load_asset_by_name returned (linked with --wrap, see CMakeLists.txt). decode_yay0 then
 * knows which kind of big-endian file it just decoded. */
int pm_debug_has(const char* word);
extern void* __real_load_asset_by_name(const char* name, u32* decompressedSize);
void* __wrap_load_asset_by_name(const char* name, u32* decompressedSize) {
    void* ret;
    ret = __real_load_asset_by_name(name, decompressedSize);
    last_asset_src = ret;
    strncpy(last_asset_name, name, sizeof(last_asset_name) - 1);
    last_asset_name[sizeof(last_asset_name) - 1] = 0;
    return ret;
}

void* pm_decode_asset(const char* name, unsigned* out_size) {
    u32 rom_off, comp_len, dec_len;
    void* compressed;
    u8* decoded;

    if (out_size) *out_size = 0;
    if (!find_asset(name, &rom_off, &comp_len, &dec_len) || dec_len < 16 || dec_len > 0x200000 || comp_len > 0x200000) {
        return NULL;
    }
    compressed = general_heap_malloc(comp_len);
    decoded = general_heap_malloc(dec_len);
    if (!compressed || !decoded) return NULL;
    dma_copy((u8*)rom_off, (u8*)rom_off + comp_len, compressed);
    if (comp_len >= 4 && ((u8*)compressed)[0] == 'Y') {
        if (!yay0_decode(compressed, comp_len, decoded, dec_len)) {
            general_heap_free(compressed);
            general_heap_free(decoded);
            return NULL;
        }
    } else {
        u32 n = comp_len < dec_len ? comp_len : dec_len;
        bcopy(compressed, decoded, n);
    }
    general_heap_free(compressed);
    if (out_size) *out_size = dec_len;
    return decoded;
}

/* Debug switch "scripts": log every live script's position. */
extern ScriptList* gCurrentScriptListPtr;
void pm_dump_scripts(void) {
    s32 i;
    for (i = 0; i < MAX_SCRIPTS; i++) {
        Evt* e = (*gCurrentScriptListPtr)[i];
        if (e && e->id) {
            pm_log_d("evt %d cur %d fn %p cl %d first %p flags %x blk %d off %d wait %d", e->id, e->curOpcode, e->callFunction, (s32)(e->ptrCurLine - e->ptrFirstLine), e->ptrFirstLine, e->stateFlags, e->blocked,
                (s32)(e->ptrNextLine - e->ptrFirstLine), e->loopDepth);
        }
    }
}

/* S30b: all 421 maps are linked, the GotoMap guard is gone. The wraps log the map change (warp hook, shot mode, data probe). */
/* STREAM5: the ROM ranges (compressed bytes) of the shape and hit of map (a, m) and of its exits: the warm set. Protected before the
 * worker reads (pm_rom_warm_post). A resident image (pm_rom_streams 0): nothing. */
void pm_rom_warm_post(const unsigned (*r)[2], unsigned n);
int pm_rom_streams(void);
static void pm_warm_post_for(s32 a, s32 m) {
    u32 rg[64][2];
    unsigned n = 0, e;
    int node = pm_mc_node(a, m);
    if (!pm_rom_streams() || node < 0) return;
    for (e = pm_map_graph.first[node]; e <= pm_map_graph.first[node + 1] && n < 64u; e++) {
        unsigned nb = e == pm_map_graph.first[node] ? (unsigned)node : pm_map_graph.edge[e - 1u];
        s32 a2, m2;
        char sn[24], hn[24];
        u32 off, cl, dl;
        if (!pm_mc_area_map(nb, &a2, &m2)) continue;
        snprintf(sn, sizeof sn, "%s_shape", gAreas[a2].maps[m2].id);
        snprintf(hn, sizeof hn, "%s_hit", gAreas[a2].maps[m2].id);
        if (find_asset(sn, &off, &cl, &dl) && cl) { rg[n][0] = off; rg[n][1] = cl; n++; }
        if (n < 64u && find_asset(hn, &off, &cl, &dl) && cl) { rg[n][0] = off; rg[n][1] = cl; n++; }
    }
    pm_rom_warm_post((const unsigned (*)[2])rg, n);
}
/* MAPX-4: post the Yay0 decode of the target map's shape and hit (the names load_map_by_IDs builds, world.c) to the core-1 prefetch. */
static void map_prefetch(void) {
    extern void pm_prefetch_post(const char* shape, const unsigned char* ssrc, unsigned scl, unsigned sdec, const char* hit, const unsigned char* hsrc, unsigned hcl, unsigned hdec, const char* bg, const unsigned char* bsrc, unsigned bcl, unsigned bdec);
    s32 a = gGameStatusPtr->areaID, m = gGameStatusPtr->mapID;
    if (a < 0 || a >= (s32)ARRAY_COUNT(gAreas) || m < 0 || m >= gAreas[a].mapCount) return;
    char sn[24], hn[24];
    const unsigned char* src[2] = { NULL, NULL };
    u32 dec[2] = { 0, 0 }, clen[2] = { 0, 0 };
    snprintf(sn, sizeof sn, "%s_shape", gAreas[a].maps[m].id);
    snprintf(hn, sizeof hn, "%s_hit", gAreas[a].maps[m].id);
    for (int i = 0; i < 2; i++) {
        u32 off, cl, dl;
        if (i == 1 && pm_mc_held_map(a, m)) continue; /* BUDGET7: the store holds this hit: no prefetch decode of it */
        if (!find_asset(i ? hn : sn, &off, &cl, &dl)) continue;
        src[i] = pm_rom_ptr(off, cl);
        dec[i] = dl; clen[i] = cl;
    }
    pm_prefetch_post(sn, src[0], clen[0], dec[0], hn, src[1], clen[1], dec[1], NULL, NULL, 0, 0);
    pm_warm_post_for(a, m); /* STREAM5: the target map and its exits warm in the ROM cache */
    { extern void pm_prefetch_files(const char* shape); pm_prefetch_files(sn); } /* MTX2; MTX7: the .nds header, .seam and .dlc reads are posted with the shape at the fade start, not at the first covered step:
     * 4 idle steps were too short for the lowest-priority prefetch thread, and the load waited up to 342 ms in pm_pf_fopen (xfer2 seam) */
}
/* BTLWIPE F5: post the Yay0 decode of the battle stage's shape, hit and background when the star wipe has closed (PRE_BATTLE_LOAD, encounter.c, the
 * first step with the screen black), about 16 steps before BTL_SUBSTATE_NORMAL_START_INIT decodes them (btl_states_actions.c). Not at the
 * start of the wipe: the decode is one long call without a system call, and Azahar did not switch core 1 back to the logic thread inside
 * it (the longest wipe step went 4.0 -> 28.3 ms). battleID and stageID are the ones PRE_BATTLE_LOAD gives
 * load_battle and set_battle_stage (no formation override there); the stage is the one load_battle_section and that state pick. The
 * battle area tables are linked (static). BTLPF: the stage background (stage->bg) is posted too (it was decoded on the game thread). */
static Stage* btl_stage_of(s32 battleID, s32 stageID) {
    u32 area = UNPACK_BTL_AREA(battleID), idx = UNPACK_BTL_INDEX(battleID);
    if (area >= (u32)ARRAY_COUNT(gBattleAreas)) return NULL;
    BattleArea* ba = &gBattleAreas[area];
    Battle* battle = ba->battles ? &(*ba->battles)[idx] : NULL;
    Stage* stage = stageID >= 0 && ba->stages ? (*ba->stages)[stageID].stage : battle ? battle->stage : NULL;
    return stage && stage->shape ? stage : NULL;
}
/* BTLPF: the shape file reads (.nds header, .seam, .dlc) of the battle stage, posted when the encounter starts (PRE_BATTLE_INIT, before the
 * wipe), so pm_dlc_preload (the first shape decode of the battle, game thread) takes them from memory. Before this, the battle read them with fopen on the game thread. */
/* BTLSTG: the battle's staged assets, planned at the encounter start with the files: the area section bytes (load_battle_section dma_copy)
 * and the decoded sprite of each formation actor part (spr_load_npc_sprite: the sprite index is the high half of the status-1 anim, the
 * same index spr_load_sprite gets as idx = sprite index - 1). The ROM sizes come from the resident ROM image (pm_rom_ptr); a NULL there
 * plans nothing for that asset, and the loader reads ROM itself. */
extern s32 SpriteDataHeader[3];
s32 get_npc_anim_for_status(AnimID* animations, s32 statusKey);
void pm_bs_begin(void); void pm_bs_add(int kind, unsigned key, unsigned src, unsigned clen, unsigned dec); void pm_bs_submit(void);
static unsigned btl_be32(const unsigned char* p) { return ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) | ((unsigned)p[2] << 8) | p[3]; }
static void btl_stage_sprite(s32 spriteIndex) {
    unsigned idx = (unsigned)spriteIndex - 1u, base = (unsigned)SpriteDataHeader[2];
    const unsigned char* ent = pm_rom_ptr(base + idx * 4u, 8);
    if (!ent) return;
    unsigned e0 = btl_be32(ent), e1 = btl_be32(ent + 4);
    unsigned clen = (e1 - e0 + 7u) & ~7u;
    if (e1 < e0 || clen < 16u || clen > 0x40000u) return;
    const unsigned char* hdr = pm_rom_ptr(base + e0, 8);
    if (!hdr) return;
    unsigned dec = btl_be32(hdr + 4);
    if (dec < 16u || dec > 0x40000u) return;
    pm_bs_add(1, idx, base + e0, clen, dec);
}
void pm_btl_prefetch_files(s32 battleID, s32 stageID) {
    extern void pm_prefetch_files(const char* shape);
    u32 area = UNPACK_BTL_AREA(battleID), idx = UNPACK_BTL_INDEX(battleID);
    Stage* stage = btl_stage_of(battleID, stageID);
    if (stage) pm_prefetch_files(stage->shape);
    if (area >= (u32)ARRAY_COUNT(gBattleAreas)) return;
    BattleArea* ba = &gBattleAreas[area];
    pm_bs_begin();
    if (ba->dmaStart && ba->dmaEnd && ba->dmaEnd > ba->dmaStart) {
        unsigned st = (unsigned)(uintptr_t)ba->dmaStart, len = (unsigned)((u8*)ba->dmaEnd - (u8*)ba->dmaStart);
        pm_bs_add(0, st, st, len, len);
    }
    Battle* battle = ba->battles ? &(*ba->battles)[idx] : NULL;
    if (battle && battle->formation) {
        for (s32 r = 0; r < battle->formationSize; r++) {
            ActorBlueprint* actor = (*battle->formation)[r].actor;
            if (!actor || !actor->partsData) continue;
            for (s32 p = 0; p < actor->partCount; p++) {
                ActorPartBlueprint* part = &actor->partsData[p];
                if (!part->idleAnimations) continue;
                s32 spr = (get_npc_anim_for_status((AnimID*)part->idleAnimations, 1) >> 16) & 0x7FFF;
                if (spr) btl_stage_sprite(spr);
            }
        }
    }
    pm_bs_submit();
}
/* BTLSTG: PRE_BATTLE_LOAD (the wipe is closed): a retry of the slots that had no memory at the plan. */
void pm_btl_stage_retry(void) { extern void pm_bs_retry(void); pm_bs_retry(); }
void pm_btl_prefetch(s32 battleID, s32 stageID) {
    extern void pm_prefetch_post(const char* shape, const unsigned char* ssrc, unsigned scl, unsigned sdec, const char* hit, const unsigned char* hsrc, unsigned hcl, unsigned hdec, const char* bg, const unsigned char* bsrc, unsigned bcl, unsigned bdec);
    Stage* stage = btl_stage_of(battleID, stageID);
    if (!stage) return;
    const char* nm[3] = { stage->shape, stage->hit, stage->bg };
    const unsigned char* src[3] = { NULL, NULL, NULL };
    u32 dec[3] = { 0, 0, 0 }, clen[3] = { 0, 0, 0 };
    for (int i = 0; i < 3; i++) {
        u32 off, cl, dl;
        if (!nm[i] || !find_asset(nm[i], &off, &cl, &dl)) continue;
        src[i] = pm_rom_ptr(off, cl);
        dec[i] = dl; clen[i] = cl;
    }
    pm_prefetch_post(nm[0], src[0], clen[0], dec[0], nm[1] ? nm[1] : "", src[1], clen[1], dec[1], nm[2], src[2], clen[2], dec[2]);
}
extern void __real_load_map_by_IDs(s16 areaID, s16 mapID, s16 loadType);
extern void __real_set_game_mode(s16 mode);

/* SCREEN e: the intro target's decode (state_intro.c, after its areaID and mapID are set): the same prefetch as a map change */
void pm_intro_prefetch(void) { map_prefetch(); }

s16 pm_warp_hook(s16 mode);
void pm_aspect_for_mode(s16 mode, s32* wide, s32* stretch); /* SCREEN: game_modes.c */
void pm_walk_drain(const char* why); /* nd_walk.c, CORE2-3b */
void pm_tex_scene_begin(const char* name); /* ROOMTEX: pm_tex.c */
_Static_assert(PM_MW_WORLD == GAME_MODE_WORLD && PM_MW_CHANGE_MAP == GAME_MODE_CHANGE_MAP && PM_MW_END_FILE_SELECT == GAME_MODE_END_FILE_SELECT, "pm_modewait.h ids");
void __wrap_set_game_mode(s16 mode) {
    { /* MTX8, MODEWAIT: no wait when the new mode frees no scene data and the aspect flags that the walker reads (pm_wide, pm_stretch) stay (pm_modewait.h);
       * the flags come from pm_aspect_for_mode (game_modes.c), the same call set_game_mode makes */
        extern int pm_wide, pm_stretch; s32 w_, s_;
        pm_aspect_for_mode(mode, &w_, &s_);
        if (pm_mode_wait_needed(mode, w_, s_, pm_wide, pm_stretch)) pm_walk_read("mode", pm_walk_stamp()); } /* MTX1 */ /* a mode change loads and frees scene data */
    mode = pm_warp_hook(mode); /* slice W01 debug switches warp, story, preset */
    if (mode == GAME_MODE_ENTER_WORLD) pm_cheat_enter_world(); /* CHEATSAVE: the slot's cheat file (pm_cheatsave.c) */
    {
        extern unsigned pm_frame_count(void);
        char sm[16];
        pm_log_d("game mode %d frame %u", mode, pm_frame_count());
        pm_ph_scene_mode(mode);
        if (pm_debug_value("shotmode", sm, sizeof sm) && atoi(sm) == mode) { /* X01: shotmode=<mode>:<n> the window of n frames from the change to <mode>; one shot file, its last frame (SHOT-1, pm_gpu.c dump_shot) */
            const char* c = strchr(sm, ':');
            extern void pm_gpu_shot_burst(int n);
            pm_gpu_shot_burst(c ? atoi(c + 1) : 60);
        }
    }
    if (mode == GAME_MODE_BATTLE) pm_tex_scene_begin("battle"); /* ROOMTEX: scene starts at a battle start (battle.c:149) and at END_BATTLE (btl_states_actions.c:2168, :4499) */
    else if (mode == GAME_MODE_END_BATTLE) { pm_tex_scene_begin("battle end"); pm_xfer_btx_begin(); map_prefetch(); { extern void nd_warm_begin(void); nd_warm_begin(); } /* COINTEX2: the coin frames' warm loads run in the covered steps (state_step_end_battle) */ } /* BTLLAG: the xfer bexit line; the world map of the return (areaID, mapID are still the world map) posts its shape and files to core 1 at the battle end, about 5 steps before state_step_end_battle loads it on the game thread (the load took 59 ms of one covered step on Azahar: Yay0/shape 32 ms, 74 ROM reads) */
    if (mode == GAME_MODE_CHANGE_MAP) { pm_xfer_map_begin(); map_prefetch(); } /* MAPX-1: the fade out starts the xfer line; MAPX-4: the target's shape and hit decode on core 1 */
    if (mode == GAME_MODE_WORLD) {
        extern void pm_warp_world_mode(unsigned frame);
        extern unsigned pm_frame_count(void);
        pm_warp_world_mode(pm_frame_count());
    }
    { const unsigned ht0 = pm_ticks(); /* HITCH */
      __real_set_game_mode(mode);
      pm_hitch_add(HT_MODE, pm_ticks() - ht0); }
}

void __wrap_load_map_by_IDs(s16 areaID, s16 mapID, s16 loadType) {
    unsigned xt0 = pm_xf.on ? pm_ticks() : 0u; /* MAPX-1: the load and audio stage ticks of the xfer line */
    pm_walk_read("map", pm_walk_stamp()); /* MTX1: the reader entries only */
    pm_audio_join_at(0); /* AU2; MAPX-5b: the control job joins (it may read what the load writes); the mixer render queue is not drained: it reads only
                          * its own command ring and the sample data (docs/plans/AU2_design.md), and the ROM is in RAM. The drain waited about 100 ms on Azahar. */
    if (pm_xf.on) pm_xf.au_t += pm_ticks() - xt0;
    {
        extern unsigned pm_pad_scans;
        pm_log_d("load map area %d map %d scan %u", areaID, mapID, pm_pad_scans);
        pm_ph_scene_map(areaID, mapID);
    }
    pm_mem_log("map");
    {
        extern void pm_mapdata_probe(const char* id);
        s16 pa = loadType == LOAD_FROM_MAP ? areaID : gGameStatusPtr->areaID, pmap = loadType == LOAD_FROM_MAP ? mapID : gGameStatusPtr->mapID;
        { /* ROOMTEX: a map load is a scene start, named by its area:map ids */
            extern void pm_tex_scene_begin(const char* name);
            char nm[24];
            snprintf(nm, sizeof nm, "map %d:%d", (int)pa, (int)pmap);
            pm_tex_scene_begin(nm);
        }
        pm_mapdata_probe(gAreas[pa].maps[pmap].id); /* slice MS01 debug switch dataprobe */
    }
    pm_lag_begin();
    { /* BUDGET6: commit the last neighbour hits, plan this map (evicts by distance then LRU), name its hit */
        s16 ca = loadType == LOAD_FROM_MAP ? areaID : gGameStatusPtr->areaID, cm = loadType == LOAD_FROM_MAP ? mapID : gGameStatusPtr->mapID;
        int node = pm_mc_node(ca, cm);
        mc_cur_node = -1;
        if (pm_mc_init()) {
            pm_mc_commit();
            if (node >= 0) {
                pm_mc_plan(node);
                mc_cur_node = node;
                snprintf(mc_cur_hit, sizeof mc_cur_hit, "%s_hit", gAreas[ca].maps[cm].id);
            }
        }
    }
    mc_n_hit = mc_n_miss = 0; /* BUDGET7: counts of this load */
    { const unsigned ht0 = pm_ticks(); /* HITCH */
      __real_load_map_by_IDs(areaID, mapID, loadType);
      pm_hitch_add(HT_MAP, pm_ticks() - ht0); pm_lag_load_t = pm_ticks() - ht0; }
    if (mc_cur_node >= 0) pm_mc_post(mc_cur_node); /* BUDGET6: the exits' hits, decoded on the prefetch thread for the next load */
    pm_mc_log(); /* BUDGET7: the end of the map load */
    pm_maplag_hold = PM_MAPLAG_HOLD; /* MAPLAG (a): the fade-in of a map change keeps full cover PM_MAPLAG_HOLD more steps */
    if (pm_xf.on) pm_xf.load_t += pm_ticks() - xt0;
    pm_xfer_map_load(loadType == LOAD_FROM_MAP ? areaID : gGameStatusPtr->areaID, loadType == LOAD_FROM_MAP ? mapID : gGameStatusPtr->mapID);
}

/* BTLWIPE: the load step of the xfer battle line */
extern void __real_load_battle_section(void);
void __wrap_load_battle_section(void) {
    unsigned t0 = pm_ticks();
    __real_load_battle_section();
    pm_xfer_btl_load(pm_ticks() - t0);
}
/* MAPLAG (a): the real call sets the overlay of this step from the progress, then lowers it; a held step puts the progress back to 255. */
extern s16 __real_update_enter_map_screen_overlay(s16* progress);
s16 __wrap_update_enter_map_screen_overlay(s16* progress) {
    const int full = *progress >= 255;
    const s16 r = __real_update_enter_map_screen_overlay(progress);
    if (pm_maplag_keep(&pm_maplag_hold, get_game_mode() == GAME_MODE_CHANGE_MAP, full)) { *progress = 255; return 0; }
    return r;
}

/* MS01: a linked map has PM_MAP_DMA_TAG as dmaStart and dmaEnd (3ds/stub_include/map_rom_ranges.h), so load_map_by_IDs calls
 * dma_copy for it, at the place where the N64 copied the overlay. The overlay has no ROM data here. The call restores the static data of
 * the map instead (pm_mapdata.c), like the overlay copy did. gMapConfig is set by then. */
extern MapConfig* gMapConfig;
extern u32 __real_dma_copy(u8* romStart, u8* romEnd, void* vramDest);
u32 __wrap_dma_copy(u8* romStart, u8* romEnd, void* vramDest) {
    pm_ovl_load(romStart, romEnd); /* BEHAVFIX: the statics of a linked code overlay, where the N64 copied it */
    if (romStart == (u8*)0x70000001 && romEnd == romStart) {
        extern void pm_mapdata_enter(const char* id);
        pm_mapdata_enter(gMapConfig->id);
        return 0;
    }
    pm_audio_pump(); /* AUHITCH: asset, texture and sprite reads of a load */
    return __real_dma_copy(romStart, romEnd, vramDest);
}

/* BEHAVFIX: the pause and file menu overlays load through nuPiReadRomOverlay (it also cleared .bss on the N64). */
extern void __real_nuPiReadRomOverlay(NUPiOverlaySegment* segment);
void __wrap_nuPiReadRomOverlay(NUPiOverlaySegment* segment) {
    pm_ovl_load(segment->romStart, segment->romEnd);
    { const unsigned ht0 = pm_ticks(); /* HITCH */
      __real_nuPiReadRomOverlay(segment);
      pm_hitch_add(HT_OVL, pm_ticks() - ht0); }
}
