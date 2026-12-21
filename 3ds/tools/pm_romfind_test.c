/* ASSETS S9 host test: ROM auto-find (pm_romfind.c). Seeded synthetic heads only; no ROM bytes are read.
 * Build: gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/pmrfd 3ds/tools/pm_romfind_test.c 3ds/src/pm_romfind.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pm_romfind.h"

static int bad = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL pm_romfind: %s\n", msg); bad++; } } while (0)

/* head: a z64 header word (big-endian 0x80371240) and seeded bytes after it */
static void make_head(unsigned char* h, unsigned seed) {
    unsigned s = seed * 2654435761u + 1u;
    for (unsigned i = 0; i < PM_ROMFIND_HEAD_BYTES; i++) {
        s = s * 1103515245u + 12345u;
        h[i] = (unsigned char)(s >> 16);
    }
    h[0] = 0x80; h[1] = 0x37; h[2] = 0x12; h[3] = 0x40;
}

int main(void) {
    unsigned char* a = malloc(PM_ROMFIND_HEAD_BYTES);
    unsigned char* b = malloc(PM_ROMFIND_HEAD_BYTES);
    unsigned char* x = malloc(PM_ROMFIND_HEAD_BYTES);
    make_head(a, 1);
    make_head(b, 2);
    make_head(x, 3);
    const unsigned long long US = 0x02800000ULL;

    /* the table: US is accepted, the other rows are listed only */
    CHECK(pm_rom_regions_n == 4, "region table has 4 rows (us, pal, jp, ique)");
    CHECK(pm_rom_regions[0].accepted == 1 && pm_rom_regions[0].size == US && pm_rom_regions[0].head_fnv == 0x0244636Cu,
          "US row: accepted, size 0x02800000, head FNV 0x0244636C (pm_os.c)");
    for (unsigned k = 1; k < pm_rom_regions_n; k++)
        CHECK(pm_rom_regions[k].accepted == 0, "PAL/JP/iQue rows are not accepted yet");

    /* a local table: region 0 is the head of a, accepted */
    PmRomRegion tab[2];
    tab[0].name = "t0"; tab[0].size = US; tab[0].head_fnv = pm_romfind_fnv(a, PM_ROMFIND_HEAD_BYTES); tab[0].accepted = 1; tab[0].sha1 = "";
    tab[1].name = "t1"; tab[1].size = US; tab[1].head_fnv = pm_romfind_fnv(b, PM_ROMFIND_HEAD_BYTES); tab[1].accepted = 0; tab[1].sha1 = "";

    PmRomCand ca = pm_romfind_cand(US, a);
    PmRomCand cb = pm_romfind_cand(US, b);
    PmRomCand cx = pm_romfind_cand(US, x);
    unsigned reg = 99;

    /* good ROM: a matches region 0 */
    CHECK(pm_romfind_match(&ca, &tab[0]) == 1, "good ROM matches its accepted region");
    CHECK(pm_romfind_pick(&ca, 1, tab, 2, &reg) == 0 && reg == 0, "good ROM picked, region 0");

    /* b matches only the NOT accepted row: never picked */
    CHECK(pm_romfind_pick(&cb, 1, tab, 2, &reg) == -1, "a region with accepted 0 is never picked");

    /* wrong size: one byte short */
    PmRomCand cs = ca;
    cs.size = US - 1;
    CHECK(pm_romfind_pick(&cs, 1, tab, 2, &reg) == -1, "wrong size refused");

    /* wrong magic: byte-swapped header word */
    PmRomCand cm = ca;
    cm.magic = 0x37804012u;
    CHECK(pm_romfind_pick(&cm, 1, tab, 2, &reg) == -1, "byte-swapped magic refused");

    /* wrong head: one byte of the first 64 KB changed */
    unsigned char* a2 = malloc(PM_ROMFIND_HEAD_BYTES);
    memcpy(a2, a, PM_ROMFIND_HEAD_BYTES);
    a2[0x8000] ^= 0x01;
    PmRomCand ch = pm_romfind_cand(US, a2);
    CHECK(pm_romfind_pick(&ch, 1, tab, 2, &reg) == -1, "changed head byte refused");
    free(a2);

    /* the first good candidate of two is picked (index 1 here: x is wrong, a is good) */
    PmRomCand two[2] = { cx, ca };
    CHECK(pm_romfind_pick(two, 2, tab, 2, &reg) == 1 && reg == 0, "second candidate picked when the first is wrong");

    /* the real table: the US head of a seeded head does not match the US FNV */
    CHECK(pm_romfind_pick(&ca, 1, pm_rom_regions, pm_rom_regions_n, &reg) == -1, "a seeded head is not the US ROM");

    /* folder scan: a folder with no ROM gives 0 and writes nothing */
    char out[300] = "";
    CHECK(pm_rom_find_in_dir("build3ds/out/no_such_rom_dir", out, sizeof out) == 0, "missing folder gives 0");
    CHECK(out[0] == 0, "missing folder writes no path");

    free(a); free(b); free(x);
    printf("pm_romfind test: regions %u, bad %d\n", pm_rom_regions_n, bad);
    return bad ? 1 : 0;
}
