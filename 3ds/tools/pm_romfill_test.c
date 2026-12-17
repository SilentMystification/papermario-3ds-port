/* ASSETS S4 host test: pm_romfill on a synthetic ROM (seeded bytes, no real ROM). A wrong size must FAIL. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pm_romfill.h"

#define ROMSZ 4096
static unsigned char rom[ROMSZ];
static const unsigned char* rd(unsigned a, unsigned n) { return (a <= ROMSZ && n <= ROMSZ - a) ? rom + a : NULL; }
static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL pm_romfill: %s\n", m); fails++; } } while (0)

int main(void) {
    unsigned s = 12345u;
    for (int i = 0; i < ROMSZ; i++) { s = s * 1664525u + 1013904223u; rom[i] = (unsigned char)(s >> 24); }
    CHECK(pm_romfill_fnv("a", 1) == 0xE40C292Cu, "fnv vector");
    /* Vtx: independent expectation of the swap */
    unsigned char v[48], want[48];
    PmRomFillEnt ev = { "v", 0x100, 48, PM_ROMFILL_VTX, 0 };
    CHECK(pm_romfill_one(&ev, v, rd) == 0, "vtx ok");
    for (int k = 0; k < 3; k++) {
        const unsigned char* r = rom + 0x100 + 16 * k;
        for (int j = 0; j < 6; j++) {
            unsigned short be = (unsigned short)(r[2 * j] << 8 | r[2 * j + 1]);
            want[16 * k + 2 * j] = (unsigned char)(be & 255); /* little-endian store of the u16 */
            want[16 * k + 2 * j + 1] = (unsigned char)(be >> 8);
        }
        memcpy(want + 16 * k + 12, r + 12, 4);
    }
    CHECK(memcmp(v, want, 48) == 0, "vtx swap");
    unsigned char raw[40];
    PmRomFillEnt er = { "r", 0x200, 40, PM_ROMFILL_RAW, 0 };
    CHECK(pm_romfill_one(&er, raw, rd) == 0 && memcmp(raw, rom + 0x200, 40) == 0, "raw copy");
    /* seeded wrong sizes must fail */
    PmRomFillEnt bad1 = { "v", 0x100, 40, PM_ROMFILL_VTX, 0 };
    CHECK(pm_romfill_one(&bad1, v, rd) == 1, "vtx size 40 must fail");
    PmRomFillEnt bad2 = { "r", ROMSZ - 8, 40, PM_ROMFILL_RAW, 0 };
    CHECK(pm_romfill_one(&bad2, raw, rd) == 2, "range past the ROM must fail");
    PmRomFillEnt bad3 = { "x", 0, 16, 7, 0 };
    CHECK(pm_romfill_one(&bad3, raw, rd) == 1, "unknown kind must fail");
    /* all: two good rows and one bad row */
    PmRomFillEnt tab[3] = { ev, er, bad2 };
    unsigned char d0[48], d1[40], d2[40];
    void* dst[3] = { d0, d1, d2 };
    CHECK(pm_romfill_all(tab, 3, dst, rd) == 1, "all counts one bad row");
    /* stream: a file with the ROM (by offset) and a file with a blob (by blob offset) give the same arrays as the pointer reader */
    {
        PmRomFillEnt st[2] = { { "v", 0x100, 48, PM_ROMFILL_VTX, 0 }, { "r", 0x200, 40, PM_ROMFILL_RAW, 48 } };
        unsigned char a0[48], a1[40], b0[48], b1[40];
        void* da[2] = { a0, a1 };
        void* db[2] = { b0, b1 };
        FILE* f = tmpfile();
        fwrite(rom, 1, ROMSZ, f);
        CHECK(pm_romfill_stream(f, 0, 0, st, 2, da) == 0, "stream sd ok");
        CHECK(memcmp(a0, want, 48) == 0 && memcmp(a1, rom + 0x200, 40) == 0, "stream sd bytes");
        fclose(f);
        f = tmpfile();
        fwrite("HEAD", 1, 4, f); /* the packed image stands before the blob: base 4 */
        fwrite(rom + 0x100, 1, 48, f);
        fwrite(rom + 0x200, 1, 40, f);
        CHECK(pm_romfill_stream(f, 4, 1, st, 2, db) == 0, "stream blob ok");
        CHECK(memcmp(b0, want, 48) == 0 && memcmp(b1, rom + 0x200, 40) == 0, "stream blob bytes");
        /* seeded faults: a file one byte short fails the last row; a wrong row size (vtx 40) fails */
        PmRomFillEnt sf[2] = { { "v", 0x100, 40, PM_ROMFILL_VTX, 0 }, { "r", 0x200, 40, PM_ROMFILL_RAW, 48 } };
        CHECK(pm_romfill_stream(f, 4, 1, sf, 2, db) == 1, "stream wrong vtx size must fail");
        fclose(f);
        f = tmpfile();
        fwrite("HEAD", 1, 4, f);
        fwrite(rom + 0x100, 1, 48, f);
        fwrite(rom + 0x200, 1, 39, f);
        CHECK(pm_romfill_stream(f, 4, 1, st, 2, db) == 1, "stream short file must fail");
        fclose(f);
    }
    if (fails) return 1;
    printf("pm_romfill test ok\n");
    return 0;
}
