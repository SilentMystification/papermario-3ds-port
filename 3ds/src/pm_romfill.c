/* ASSETS S4: fill the ROM asset arrays of the lite build from the ROM in RAM. Rows: romfill_tab.c. See pm_romfill.h. */
#include <stdio.h>
#include "pm_romfill.h"

unsigned pm_romfill_fnv(const void* p, unsigned n) {
    const unsigned char* b = (const unsigned char*)p;
    unsigned h = 2166136261u;
    for (unsigned i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
    return h;
}

void pm_romfill_conv(int kind, void* dst, unsigned size) {
    unsigned char* d = (unsigned char*)dst;
    if (kind != PM_ROMFILL_VTX) return;
    for (unsigned v = 0; v < size; v += 16) {
        for (unsigned k = 0; k < 12; k += 2) {
            unsigned char t = d[v + k];
            d[v + k] = d[v + k + 1];
            d[v + k + 1] = t;
        }
    }
}

static int row_ok(const PmRomFillEnt* e) {
    if (e->kind != PM_ROMFILL_VTX && e->kind != PM_ROMFILL_RAW) return 0;
    return !(e->kind == PM_ROMFILL_VTX && (e->size & 15u));
}

int pm_romfill_one(const PmRomFillEnt* e, void* dst, PmRomFillRd rd) {
    unsigned char* d = (unsigned char*)dst;
    if (!row_ok(e)) return 1;
    const unsigned char* s = rd(e->off, e->size);
    if (!s) return 2;
    for (unsigned i = 0; i < e->size; i++) d[i] = s[i];
    pm_romfill_conv(e->kind, d, e->size);
    return 0;
}

unsigned pm_romfill_stream(void* f, unsigned base, int by_blob, const PmRomFillEnt* tab, unsigned n, void* const* dst) {
    FILE* fp = (FILE*)f;
    unsigned bad = 0;
    for (unsigned i = 0; i < n; i++) {
        const PmRomFillEnt* e = &tab[i];
        long at = (long)(base + (by_blob ? e->blob : e->off));
        if (!row_ok(e) || fseek(fp, at, SEEK_SET) != 0 || fread(dst[i], 1, e->size, fp) != e->size) { bad++; continue; }
        pm_romfill_conv(e->kind, dst[i], e->size);
    }
    return bad;
}

unsigned pm_romfill_all(const PmRomFillEnt* tab, unsigned n, void* const* dst, PmRomFillRd rd) {
    unsigned bad = 0;
    for (unsigned i = 0; i < n; i++)
        if (pm_romfill_one(&tab[i], dst[i], rd)) bad++;
    return bad;
}

#ifdef PM_NOASSET
/* Lite build: fill every array once, right after pm_rom_init, straight from rom.pak (fill blob) or the SD ROM. The line holds the row count,
 * the failed rows and the FNV of all filled bytes in table order (the gate line of a lite boot). */
#include "pm_port.h"
unsigned pm_rom_packed_bytes(void); /* pm_os.c */
void pm_romfill_boot(void) {
    FILE* f = fopen("romfs:/rom.pak", "rb");
    int blob = f != NULL;
    if (!f) f = fopen("papermario.z64", "rb");
    if (!f) f = fopen("baserom.us.z64", "rb");
    unsigned bad = pm_romfill_n;
    if (f) {
        bad = pm_romfill_stream(f, blob ? pm_rom_packed_bytes() : 0u, blob, pm_romfill_tab, pm_romfill_n, pm_romfill_dst);
        fclose(f);
    }
    unsigned h = 2166136261u;
    for (unsigned i = 0; i < pm_romfill_n; i++) {
        unsigned x = pm_romfill_fnv(pm_romfill_dst[i], pm_romfill_tab[i].size);
        h = (h ^ x) * 16777619u;
    }
    pm_log_w("romfill rows %u failed %u fnv %08x (%s)", pm_romfill_n, bad, h, blob ? "rom.pak" : "sd rom");
}
#endif
