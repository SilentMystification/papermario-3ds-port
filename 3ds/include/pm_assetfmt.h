/* pm_assetfmt.h: format numbers of the derived asset items and the pure redo rule (ASSETS S7).
 * Items: PM_ASSET_* below. One format number per item (PM_ASSETFMT_CUR). Bump the number of one item to redo that item only.
 * data/manifest.txt is a build output of the console (never committed). Its text, read by pm_assetfmt_parse:
 *   rom <hex>        the ROM header FNV (hex digits, optional 0x)
 *   item <n> <fmt>   item n (0 to PM_ASSET_ITEMS-1) was made with format number fmt (decimal, not 0)
 * Tokens are separated by spaces, tabs, CR or LF. Other words are ignored.
 * pm_assetfmt_redo: an item must be redone when the manifest is missing or has no rom line, the ROM FNV differs,
 * the item line is missing, or its format number differs from PM_ASSETFMT_CUR. Nothing else decides a redo.
 * Pure: no file, no heap, no division, no double. */
#ifndef PM_ASSETFMT_H
#define PM_ASSETFMT_H

#include <stdint.h>
#include <stddef.h>

enum {
    PM_ASSET_SHAPE = 0,  /* romfs shape folder (S5) */
    PM_ASSET_ARR,        /* asset arrays copied from the ROM (S4) */
    PM_ASSET_TEXKEY,     /* texkey patch table */
    PM_ASSET_GFXTAB,     /* gfx table (nd_gfx_tab.c) */
    PM_ASSET_NTAB,       /* ntab descriptors (nd_ntab_descs.c) */
    PM_ASSET_IMGFX,      /* imgfx table (nd_imgfx_tab.c) */
    PM_ASSET_PSO,        /* pso table (nd_pso_tab.c) */
    PM_ASSET_ITEMS
};

/* Current format number of each item. Never 0 (0 in a manifest means no item line). */
static inline int pm_assetfmt_cur(int item) {
    static const unsigned char fmt[PM_ASSET_ITEMS] = { 2, 1, 1, 1, 1, 1, 1 }; /* SDPACK1: shape 2 = the map pack (<name>.pk) */
    if (item < 0 || item >= PM_ASSET_ITEMS) return 0;
    return fmt[item];
}

typedef struct PmAssetManifest {
    int valid;                          /* 1 when the text had a rom line */
    uint32_t rom_fnv;                   /* ROM header FNV of the boot that wrote the manifest */
    unsigned fmt[PM_ASSET_ITEMS];       /* format number per item, 0 when no item line */
} PmAssetManifest;

static inline int pm_assetfmt_isws(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

static inline const char* pm_assetfmt_skip(const char* s) {
    while (pm_assetfmt_isws(*s)) s++;
    return s;
}

/* word w followed by a space or the end; returns the pointer after it, or NULL */
static inline const char* pm_assetfmt_word(const char* s, const char* w) {
    size_t n = 0;
    while (w[n] && s[n] == w[n]) n++;
    if (w[n] || (s[n] && !pm_assetfmt_isws(s[n]))) return NULL;
    return s + n;
}

/* unsigned number (hex digits when hex != 0, at most 8 of them); returns the pointer after it, or NULL */
static inline const char* pm_assetfmt_num(const char* s, uint32_t* v, int hex) {
    uint32_t x = 0;
    int n = 0;
    if (hex && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    for (;;) {
        char c = *s;
        uint32_t d;
        if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
        else if (hex && c >= 'a' && c <= 'f') d = (uint32_t)(c - 'a' + 10);
        else if (hex && c >= 'A' && c <= 'F') d = (uint32_t)(c - 'A' + 10);
        else break;
        if (hex) {
            if (n >= 8) return NULL;
            x = (x << 4) | d;
        } else {
            if (x > 429496729u) return NULL;   /* x * 10 + d must stay below 2^32 */
            x = x * 10u + d;
        }
        n++;
        s++;
    }
    if (!n) return NULL;
    if (*s && !pm_assetfmt_isws(*s)) return NULL;   /* the number must end at a space or the end */
    *v = x;
    return s;
}

/* Reads the manifest text. Returns m->valid. Item lines with a bad number or an item out of range are ignored. */
static inline int pm_assetfmt_parse(const char* s, PmAssetManifest* m) {
    const char* t;
    uint32_t a, b;
    m->valid = 0;
    m->rom_fnv = 0;
    for (int i = 0; i < PM_ASSET_ITEMS; i++) m->fmt[i] = 0;
    s = pm_assetfmt_skip(s);
    while (*s) {
        if ((t = pm_assetfmt_word(s, "rom")) != NULL && (t = pm_assetfmt_num(pm_assetfmt_skip(t), &a, 1)) != NULL) {
            m->rom_fnv = a;
            m->valid = 1;
            s = t;
        } else if ((t = pm_assetfmt_word(s, "item")) != NULL && (t = pm_assetfmt_num(pm_assetfmt_skip(t), &a, 0)) != NULL
                   && (t = pm_assetfmt_num(pm_assetfmt_skip(t), &b, 0)) != NULL) {
            if (a < PM_ASSET_ITEMS && b != 0) m->fmt[a] = b;
            s = t;
        } else {
            while (*s && !pm_assetfmt_isws(*s)) s++;   /* unknown word: skip it */
        }
        s = pm_assetfmt_skip(s);
    }
    return m->valid;
}

/* 1 when item must be redone (see the top of this file), 0 when the stored item is current. m may be NULL. */
static inline int pm_assetfmt_redo(const PmAssetManifest* m, uint32_t rom_fnv, int item) {
    if (item < 0 || item >= PM_ASSET_ITEMS) return 1;
    if (!m || !m->valid || m->rom_fnv != rom_fnv) return 1;
    if (m->fmt[item] == 0 || m->fmt[item] != (unsigned)pm_assetfmt_cur(item)) return 1;
    return 0;
}

#endif
