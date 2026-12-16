/* ASSETS S4 gate, host side: fill every row of the real table (romfill_tab.c) from a real ROM file (argv[1], flat z64) and print
 * "<symbol> <kind> <size> <fnv>" per row to stdout. 3ds/tools/romfill_cmp.py compares with the compiled arrays of the full build. */
#include <stdio.h>
#include <stdlib.h>
#include "pm_romfill.h"

static unsigned char* rom;
static unsigned romsz;
static const unsigned char* rd(unsigned a, unsigned n) { return (a <= romsz && n <= romsz - a) ? rom + a : NULL; }

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    FILE* f = fopen(argv[1], "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END);
    romsz = (unsigned)ftell(f);
    rewind(f);
    rom = (unsigned char*)malloc(romsz);
    if (!rom || fread(rom, 1, romsz, f) != romsz) return 2;
    fclose(f);
    unsigned bad = 0;
    for (unsigned i = 0; i < pm_romfill_n; i++) {
        const PmRomFillEnt* e = &pm_romfill_tab[i];
        unsigned char* d = (unsigned char*)calloc(1, e->size);
        int r = pm_romfill_one(e, d, rd);
        if (r) { printf("ROW_FAIL %s %d\n", e->sym, r); bad++; }
        else printf("%s %d %u %08x\n", e->sym, e->kind, e->size, pm_romfill_fnv(d, e->size));
        free(d);
    }
    fprintf(stderr, "romfill_gate rows %u failed %u\n", pm_romfill_n, bad);
    return bad ? 1 : 0;
}
