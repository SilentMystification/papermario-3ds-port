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
    unsigned bad = 0, hp = 2166136261u;
    {   /* the stream path of the lite boot (SD ROM mode) must give the same bytes as the pointer path: FNV of all rows */
        FILE* g = fopen(argv[1], "rb");
        unsigned char** buf = (unsigned char**)calloc(pm_romfill_n, sizeof(*buf));
        void** dd = (void**)calloc(pm_romfill_n, sizeof(*dd));
        for (unsigned i = 0; i < pm_romfill_n; i++) { buf[i] = (unsigned char*)calloc(1, pm_romfill_tab[i].size); dd[i] = buf[i]; }
        unsigned sb = pm_romfill_stream(g, 0, 0, pm_romfill_tab, pm_romfill_n, dd);
        unsigned h = 2166136261u;
        for (unsigned i = 0; i < pm_romfill_n; i++) h = (h ^ pm_romfill_fnv(buf[i], pm_romfill_tab[i].size)) * 16777619u;
        fprintf(stderr, "romfill_gate stream: failed %u fnv_all %08x\n", sb, h);
        fclose(g);
    }
    for (unsigned i = 0; i < pm_romfill_n; i++) {
        const PmRomFillEnt* e = &pm_romfill_tab[i];
        unsigned char* d = (unsigned char*)calloc(1, e->size);
        int r = pm_romfill_one(e, d, rd);
        if (r) { printf("ROW_FAIL %s %d\n", e->sym, r); bad++; }
        else {
            unsigned x = pm_romfill_fnv(d, e->size);
            printf("%s %d %u %08x\n", e->sym, e->kind, e->size, x);
            hp = (hp ^ x) * 16777619u;
        }
        free(d);
    }
    fprintf(stderr, "romfill_gate pointer path fnv_all %08x\n", hp);
    fprintf(stderr, "romfill_gate rows %u failed %u\n", pm_romfill_n, bad);
    return bad ? 1 : 0;
}
