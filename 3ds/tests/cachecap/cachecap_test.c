/* cachecap_test.c: host unit for the runtime cache sizes (BUDGET5, pm_cachecap.h). Prints "cachecap ok" or the failing checks.
 * Heap sizes are the user's FACT figures: N3DS 90760 KB, O3DS CIA 29320 KB, O3DS 3dsx 12936 KB (census 7 in pm_resident test).
 * The ROM takes PM_ROM_PACKED 25748 KB of the heap (rom_remap.h); the game leaves pm_reserve_floor_bytes 3458 KB (pm_mem.c).
 * Two cases per heap: free = heap (upper bound) and free = heap minus the ROM (what the game has when the caps are read).
 */
#include <stdio.h>
#include <stdint.h>

#include "pm_cachecap.h"

static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define KB(x) ((unsigned)(x) * 1024u)
#define FLOOR      KB(3458)
#define ROM        KB(25748)
#define HEAP_N3DS  KB(90760)
#define HEAP_O3CIA KB(29320)
#define HEAP_O3DS  KB(12936)

typedef struct {
    const char* name;
    unsigned heap;
} Case;

/* Sizes that a heap of free bytes gives. */
typedef struct { unsigned slots, dsp, fx; } Caps;

static Caps caps_for(unsigned free_b) {
    Caps c;
    c.slots = pm_cap_pow2(pm_cap_share(free_b, FLOOR, PM_CAP_SHIFT_SHARE, 0u), PM_TEX_SLOT_BYTES, PM_TEX_SLOTS_OLD, PM_TEX_SLOTS_MAX);
    c.dsp = pm_cap_share(free_b, FLOOR, PM_CAP_SHIFT_SHARE, PM_DSP_CACHE_OLD);
    c.fx = pm_cap_share(free_b, FLOOR, PM_CAP_SHIFT_SHARE, PM_FXG_CAP_OLD);
    return c;
}

static unsigned total_bytes(Caps c) {
    return c.slots * PM_TEX_SLOT_BYTES + c.dsp + c.fx;
}

int main(void) {
    const Case cases[3] = { { "N3DS", HEAP_N3DS }, { "O3DS CIA", HEAP_O3CIA }, { "O3DS 3dsx", HEAP_O3DS } };
    /* Rule 1: sizes never below the old values; total never above heap minus floor (free = heap). */
    for (int k = 0; k < 3; k++) {
        Caps c = caps_for(cases[k].heap);
        CHECK(c.slots >= PM_TEX_SLOTS_OLD, "%s: slots %u below old %u", cases[k].name, c.slots, PM_TEX_SLOTS_OLD);
        CHECK(c.dsp >= PM_DSP_CACHE_OLD, "%s: dsp %u below old", cases[k].name, c.dsp);
        CHECK(c.fx >= PM_FXG_CAP_OLD, "%s: fx %u below old", cases[k].name, c.fx);
        CHECK(c.slots <= PM_TEX_SLOTS_MAX, "%s: slots %u above max", cases[k].name, c.slots);
        CHECK((c.slots & (c.slots - 1u)) == 0u, "%s: slots %u not a power of two", cases[k].name, c.slots);
        CHECK(total_bytes(c) <= pm_cap_budget(cases[k].heap, FLOOR), "%s: total %u above heap minus floor %u",
              cases[k].name, total_bytes(c), pm_cap_budget(cases[k].heap, FLOOR));
    }
    /* Rule 2: free = heap minus ROM. N3DS grows; the O3DS CIA and 3dsx stay at the old sizes. */
    {
        Caps n = caps_for(HEAP_N3DS - ROM);
        CHECK(n.slots > PM_TEX_SLOTS_OLD, "N3DS: slots %u did not grow", n.slots);
        CHECK(n.dsp > PM_DSP_CACHE_OLD, "N3DS: dsp %u did not grow", n.dsp);
        CHECK(n.fx > PM_FXG_CAP_OLD, "N3DS: fx %u did not grow", n.fx);
        CHECK(total_bytes(n) <= pm_cap_budget(HEAP_N3DS - ROM, FLOOR), "N3DS: total %u above budget", total_bytes(n));
        Caps o = caps_for(HEAP_O3CIA - ROM);
        CHECK(o.slots == PM_TEX_SLOTS_OLD && o.dsp == PM_DSP_CACHE_OLD && o.fx == PM_FXG_CAP_OLD,
              "O3DS CIA: sizes %u %u %u not the old values", o.slots, o.dsp, o.fx);
        Caps d = caps_for(0u);
        CHECK(d.slots == PM_TEX_SLOTS_OLD && d.dsp == PM_DSP_CACHE_OLD && d.fx == PM_FXG_CAP_OLD,
              "3dsx (no free heap): sizes %u %u %u not the old values", d.slots, d.dsp, d.fx);
    }
    /* Rule 3: the power-of-two rule alone, with a budget that fits exactly. */
    CHECK(pm_cap_pow2(PM_TEX_SLOT_BYTES * 1024u, PM_TEX_SLOT_BYTES, 1024u, 2048u) == 1024u, "pow2: 1024 slots that just fit");
    CHECK(pm_cap_pow2(PM_TEX_SLOT_BYTES * 2048u, PM_TEX_SLOT_BYTES, 1024u, 2048u) == 2048u, "pow2: 2048 slots that just fit");
    CHECK(pm_cap_pow2(PM_TEX_SLOT_BYTES * 4096u, PM_TEX_SLOT_BYTES, 1024u, 2048u) == 2048u, "pow2: capped at hi");
    CHECK(pm_cap_pow2(0u, PM_TEX_SLOT_BYTES, 1024u, 2048u) == 1024u, "pow2: no budget gives lo");

    if (fails) { printf("cachecap FAILED %d\n", fails); return 1; }
    printf("cachecap ok\n");
    return 0;
}
