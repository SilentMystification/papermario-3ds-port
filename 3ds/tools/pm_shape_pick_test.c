/* pm_shape_pick_test.c: host test of the shape base rule (3ds/include/pm_shape_pick.h, ASSETS S5 user rule 2026-12-20).
 * data first when the manifest is current; a stale manifest falls back to romfs (full build) or to a setup request (lite build);
 * a missing data folder does the same. Exit 0 when all cases hold. --seed: the wrong rule (data whenever a manifest exists) must fail. */
#include <stdio.h>
#include <string.h>
#include "pm_shape_pick.h"

static int seed;
static int fails;

/* the seeded wrong rule: trusts the data folder without its manifest format or ROM check */
static int pick_wrong(int lite, const char* manifest, uint32_t rom_fnv, int data_present) {
    (void)lite; (void)rom_fnv;
    if (data_present && manifest) return PM_SHAPE_DATA;
    return lite ? PM_SHAPE_SETUP : PM_SHAPE_ROMFS;
}

/* the seeded wrong boot decision: never asks for a setup */
static int need_wrong(const char* manifest, uint32_t rom_fnv, int data_present, int force) {
    (void)manifest; (void)rom_fnv; (void)data_present; (void)force;
    return 0;
}

static void check(const char* name, int got, int want) {
    if (got != want) { printf("FAIL %s: got %d want %d\n", name, got, want); fails++; }
}

int main(int argc, char** argv) {
    const uint32_t fnv = 0x1234abcdu;
    const char* cur = "rom 1234abcd\nitem 0 1\nitem 1 1\nitem 2 1\nitem 3 1\nitem 4 1\nitem 5 1\nitem 6 1\n";
    const char* stale_shape = "rom 1234abcd\nitem 0 2\nitem 1 1\nitem 2 1\nitem 3 1\nitem 4 1\nitem 5 1\nitem 6 1\n";
    const char* stale_arr = "rom 1234abcd\nitem 0 1\nitem 1 9\nitem 2 1\nitem 3 1\nitem 4 1\nitem 5 1\nitem 6 1\n";
    const char* no_shape_line = "rom 1234abcd\nitem 1 1\nitem 2 1\n";
    int (*pick)(int, const char*, uint32_t, int) = pick_wrong;
    if (argc > 1 && strcmp(argv[1], "--seed") == 0) seed = 1;
    if (!seed) pick = pm_shape_pick;
    check("full current data", pick(0, cur, fnv, 1), PM_SHAPE_DATA);
    check("full stale shape fmt", pick(0, stale_shape, fnv, 1), PM_SHAPE_ROMFS);
    check("full rom fnv differs", pick(0, cur, 0x7777u, 1), PM_SHAPE_ROMFS);
    check("full no manifest", pick(0, NULL, fnv, 1), PM_SHAPE_ROMFS);
    check("full data folder missing", pick(0, cur, fnv, 0), PM_SHAPE_ROMFS);
    check("lite current data", pick(1, cur, fnv, 1), PM_SHAPE_DATA);
    check("lite stale shape fmt", pick(1, stale_shape, fnv, 1), PM_SHAPE_SETUP);
    check("lite no manifest", pick(1, NULL, fnv, 1), PM_SHAPE_SETUP);
    check("lite data folder missing", pick(1, cur, fnv, 0), PM_SHAPE_SETUP);
    check("item ARR stale only (shape item current)", pick(0, stale_arr, fnv, 1), PM_SHAPE_DATA);
    check("shape item line missing", pick(0, no_shape_line, fnv, 1), PM_SHAPE_ROMFS);
    /* the boot decision (pm_shape_need_setup): seeded wrong rule never asks for a setup */
    {
        int (*need)(const char*, uint32_t, int, int) = seed ? need_wrong : pm_shape_need_setup;
        check("need: manifest missing", need(NULL, fnv, 1, 0), 1);
        check("need: stale shape item", need(stale_shape, fnv, 1, 0), 1);
        check("need: wrong ROM FNV", need(cur, 0x7777u, 1, 0), 1);
        check("need: data folder missing", need(cur, fnv, 0, 0), 1);
        check("need: force switch", need(cur, fnv, 1, 1), 1);
        check("need: all current, no redo", need(cur, fnv, 1, 0), 0);
        check("need: ARR stale only, shape current", need(stale_arr, fnv, 1, 0), 0);
        check("need: shape item line missing", need(no_shape_line, fnv, 1, 0), 1);
    }
    if (seed) {
        if (fails == 0) { printf("seed passed the rule checks\n"); return 0; }
        printf("seed caught (%d fails)\n", fails);
        return 1;
    }
    if (fails) { printf("pm_shape_pick_test FAIL (%d)\n", fails); return 1; }
    printf("pm_shape_pick_test ok 19 cases\n");
    return 0;
}
