/* ASSETS S4: fill the ROM asset arrays of the lite build from the ROM in RAM. Rows: romfill_tab.c. See pm_romfill.h. */
#include "pm_romfill.h"

unsigned pm_romfill_fnv(const void* p, unsigned n) {
    const unsigned char* b = (const unsigned char*)p;
    unsigned h = 2166136261u;
    for (unsigned i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
    return h;
}

int pm_romfill_one(const PmRomFillEnt* e, void* dst, PmRomFillRd rd) {
    unsigned char* d = (unsigned char*)dst;
    if (e->kind != PM_ROMFILL_VTX && e->kind != PM_ROMFILL_RAW) return 1;
    if (e->kind == PM_ROMFILL_VTX && (e->size & 15u)) return 1;
    const unsigned char* s = rd(e->off, e->size);
    if (!s) return 2;
    if (e->kind == PM_ROMFILL_RAW) {
        for (unsigned i = 0; i < e->size; i++) d[i] = s[i];
        return 0;
    }
    for (unsigned v = 0; v < e->size; v += 16) {
        for (unsigned k = 0; k < 12; k += 2) {
            d[v + k] = s[v + k + 1];
            d[v + k + 1] = s[v + k];
        }
        for (unsigned k = 12; k < 16; k++) d[v + k] = s[v + k];
    }
    return 0;
}

unsigned pm_romfill_all(const PmRomFillEnt* tab, unsigned n, void* const* dst, PmRomFillRd rd) {
    unsigned bad = 0;
    for (unsigned i = 0; i < n; i++)
        if (pm_romfill_one(&tab[i], dst[i], rd)) bad++;
    return bad;
}

#ifdef PM_NOASSET
/* Lite build: fill every array from the ROM in RAM (pm_rom_ptr), once, right after pm_rom_init. The line holds the row count, the failed
 * rows and the FNV of all filled bytes in table order (the gate line of a lite boot). */
#include "pm_port.h"
void pm_romfill_boot(void) {
    unsigned bad = pm_romfill_all(pm_romfill_tab, pm_romfill_n, pm_romfill_dst, pm_rom_ptr);
    unsigned h = 2166136261u;
    for (unsigned i = 0; i < pm_romfill_n; i++) {
        unsigned f = pm_romfill_fnv(pm_romfill_dst[i], pm_romfill_tab[i].size);
        h = (h ^ f) * 16777619u;
    }
    pm_log_w("romfill rows %u failed %u fnv %08x", pm_romfill_n, bad, h);
}
#endif
