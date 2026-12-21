/* romboot_test.c: host unit for STREAM9 (pm_romseg.c rs_plan, rs_cache_slots, rs_block_cap, rs_cap, rs_build). Prints "romboot ok" or the
 * failing checks. Exit 1 on a failure.
 *
 * Inputs, the boot numbers of the emulator run that stopped with "FATAL: Not enough memory for the hot ROM data" (STREAM8 lane):
 *   mem boot: heap 62164 KB, leave 3458 KB, cap 58706 KB, rom_need 25747 KB (= PM_ROM_PACKED, the sum of pm_rom_keep).
 * The other heaps of the device builds: N3DS 90760 KB, O3DS 64 MB (CIA) 29320 KB, O3DS 48 MB (3dsx) 12936 KB.
 * Pieces: 32 KB (the SD floor) and 256 KB (the cap, STREAM1). Hot set: rom_hot.h (636172 B in 73 ranges).
 *
 * Checks per case: the plan (rs_plan) gives the expected streamed flag and alloc <= cap; rs_build with rs_cap does not refuse (ns >= 0);
 * every hot range is its own segment with its exact start and length; hot_used equals the hot total; used <= alloc; ns <= rs_cap.
 * Regression: the old bound nkeep + nhot + 8 refuses the whole image (rs_build returns -1): the input that the STREAM3 unit did not
 * run (it used a cap of 4096). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pm_romseg.h"
#include "rom_remap.h"
#include "rom_hot.h"

#define KB(x) ((uint32_t)(x) * 1024u)
#define LEAVE_KB 3458u

static int fails;
#define CHECK(cond, ...) do { if (!(cond)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t hot_total(void) {
    uint32_t t = 0;
    for (unsigned h = 0; h < PM_ROM_HOT_N; h++) t += pm_rom_hot[h][1];
    return t;
}
static uint32_t keep_total(void) {
    uint32_t t = 0;
    for (unsigned k = 0; k < sizeof(pm_rom_keep) / sizeof(pm_rom_keep[0]); k++) t += pm_rom_keep[k].len;
    return t;
}
static RomSeg* keep_segs(unsigned nk) {
    RomSeg* s = malloc(nk * sizeof(RomSeg));
    for (unsigned k = 0; k < nk; k++) { s[k].start = pm_rom_keep[k].start; s[k].len = pm_rom_keep[k].len; s[k].off = 0; }
    return s;
}

static void run_case(const char* label, uint32_t heap_kb, uint32_t piece, int want_streamed) {
    unsigned nk = sizeof(pm_rom_keep) / sizeof(pm_rom_keep[0]);
    uint32_t need = PM_ROM_PACKED;
    uint32_t cap = rs_block_cap(KB(heap_kb), KB(LEAVE_KB));
    unsigned nslots = rs_cache_slots(piece);
    uint32_t cache = (uint32_t)nslots * piece;
    int streamed = -1;
    uint32_t alloc = rs_plan(cap, need, cache, &streamed);
    CHECK(alloc <= cap, "%s: alloc %u KB above cap %u KB", label, (unsigned)(alloc >> 10), (unsigned)(cap >> 10));
    CHECK(streamed == want_streamed, "%s: streamed %d, want %d (need %u KB, cache %u KB, cap %u KB)", label, streamed, want_streamed,
          (unsigned)(need >> 10), (unsigned)(cache >> 10), (unsigned)(cap >> 10));
    RomSeg* keep = keep_segs(nk);
    unsigned capn = rs_cap(nk, PM_ROM_HOT_N);
    RomSeg* segs = malloc(capn * sizeof(RomSeg));
    uint32_t used = 0, hot_used = 0;
    int ns = rs_build(segs, capn, keep, nk, (const uint32_t (*)[2])pm_rom_hot, PM_ROM_HOT_N, alloc, &used, &hot_used);
    CHECK(ns >= 0, "%s: rs_build refused (the hot set is reported as too large) with alloc %u KB and segment cap %u", label,
          (unsigned)(alloc >> 10), capn);
    if (ns >= 0) {
        unsigned hot_ok = 0;
        CHECK(hot_used == hot_total(), "%s: hot bytes resident %u, hot total %u", label, hot_used, (unsigned)hot_total());
        CHECK(used <= alloc, "%s: used %u above alloc %u", label, used, alloc);
        CHECK((unsigned)ns <= capn, "%s: %d segments above cap %u", label, ns, capn);
        for (unsigned h = 0; h < PM_ROM_HOT_N; h++) {
            int i = rs_find(segs, (unsigned)ns, pm_rom_hot[h][0]);
            if (i >= 0 && segs[i].start == pm_rom_hot[h][0] && segs[i].len == pm_rom_hot[h][1]) hot_ok++;
        }
        CHECK(hot_ok == PM_ROM_HOT_N, "%s: %u of %u hot ranges are their own resident segment", label, hot_ok, (unsigned)PM_ROM_HOT_N);
        printf("romboot %s: heap %u KB, cap %u KB, piece %u KB, %u slots = cache %u KB, streamed %d, alloc %u KB, hot %u KB resident, "
               "segments %d of cap %u\n", label, (unsigned)heap_kb, (unsigned)(cap >> 10), (unsigned)(piece >> 10), nslots,
               (unsigned)(cache >> 10), streamed, (unsigned)(alloc >> 10), (unsigned)(hot_used >> 10), ns, capn);
    }
    free(keep); free(segs);
}

int main(void) {
    /* the whole-image fit with the emulator boot numbers, and the other heaps; pieces 32 KB and 256 KB */
    run_case("N3DS", 90760u, KB(32), 0);
    run_case("O3DS 64MB", 29320u, KB(32), 1);
    run_case("O3DS 48MB", 12936u, KB(32), 1);
    run_case("emulator 96MB", 62164u, KB(32), 0);
    run_case("N3DS piece 256KB", 90760u, KB(256), 0);
    run_case("O3DS 64MB piece 256KB", 29320u, KB(256), 1);
    run_case("O3DS 48MB piece 256KB", 12936u, KB(256), 1);
    run_case("emulator 96MB piece 256KB", 62164u, KB(256), 0);

    /* the STREAM3 bound refuses the whole image (the failing input) */
    {
        unsigned nk = sizeof(pm_rom_keep) / sizeof(pm_rom_keep[0]);
        RomSeg* keep = keep_segs(nk);
        RomSeg* segs = malloc((nk + PM_ROM_HOT_N + 8u) * sizeof(RomSeg));
        uint32_t used = 0, hot_used = 0;
        int ns = rs_build(segs, nk + PM_ROM_HOT_N + 8u, keep, nk, (const uint32_t (*)[2])pm_rom_hot, PM_ROM_HOT_N, PM_ROM_PACKED, &used, &hot_used);
        CHECK(ns == -1, "the old bound (nkeep + nhot + 8 = %u) should refuse the whole image, got %d", nk + PM_ROM_HOT_N + 8u, ns);
        printf("romboot old bound %u refuses the whole image: %s (the new bound %u)\n", nk + PM_ROM_HOT_N + 8u,
               ns == -1 ? "yes" : "no", rs_cap(nk, PM_ROM_HOT_N));
        free(keep); free(segs);
    }
    CHECK(keep_total() == PM_ROM_PACKED, "the keep table sums to %u, PM_ROM_PACKED is %u", keep_total(), (unsigned)PM_ROM_PACKED);
    CHECK(hot_total() == 636172u, "the hot total is %u, the join says 636172", hot_total());
    printf("%s\n", fails ? "romboot FAILED" : "romboot ok");
    return fails ? 1 : 0;
}
