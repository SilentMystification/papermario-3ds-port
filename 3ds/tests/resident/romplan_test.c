/* romplan_test.c: host unit for STREAM1 (pm_resident.c pr_boot_plan and pr_piece_bytes). Prints "romplan ok" or the failing checks.
 * Sizes are FACT from 3ds/tools/residency_census.py output (build3ds/out/residency_census.txt, census lines named per constant).
 * OPEN: the hot audio bytes are not in the census (audio_class.tsv has no byte join). The test takes them as a parameter and
 * checks the boundary: 48 MB holds the hot audio only up to HOT_MAX_48_KB. */
#include <stdio.h>
#include <string.h>

#include "pm_resident.h"

static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define KB(x) ((uint32_t)(x) * 1024u)
#define AUDIO_BYTES  10786242u   /* census (4) FACT total audio */
#define COMMON_BYTES 2578886u    /* census (6) FACT UI and common assets */
#define LOGIC_BYTES  276517u     /* census (6) FACT world logic objects */
#define PACKED_KB    25747u      /* census (7) FACT rom_remap.h PM_ROM_PACKED 25747 KB */
#define LEAVE_KB     3458u       /* census (7) FACT pm_os.c:318 leave */
#define HEAP_O3DS48_KB 12936u    /* census (7) line 775 CALC heap 3dsx */
#define HEAP_O3DS64_KB 29320u    /* census (7) line 782 CALC heap CIA */
#define HEAP_N3DS_KB   90760u    /* census (7) line 788 CALC heap N3DS */
/* OPEN: hot audio bytes. 48 MB budget is 9478 KB; common + logic is 2788.4 KB; hot audio up to 6689 KB fits (6689.6 KB exact). */
#define HOT_MAX_48_KB 6689u

enum { I_HOT, I_COLD, I_COMMON, I_LOGIC, I_PACKED, I_N };

/* Items in the order the boot plan takes them: cold audio before the packed ROM. */
static void items(PrBootItem* it, uint32_t hot_bytes) {
    it[I_HOT].name = "hot audio"; it[I_HOT].bytes = hot_bytes; it[I_HOT].cls = PR_HOT;
    it[I_COLD].name = "cold audio"; it[I_COLD].bytes = AUDIO_BYTES - hot_bytes; it[I_COLD].cls = PR_CACHE;
    it[I_COMMON].name = "common"; it[I_COMMON].bytes = COMMON_BYTES; it[I_COMMON].cls = PR_PINNED;
    it[I_LOGIC].name = "logic"; it[I_LOGIC].bytes = LOGIC_BYTES; it[I_LOGIC].cls = PR_PINNED;
    it[I_PACKED].name = "packed rom"; it[I_PACKED].bytes = KB(PACKED_KB); it[I_PACKED].cls = PR_CACHE;
}

static uint32_t budget_of(uint32_t heap_kb) { return KB(heap_kb) - KB(LEAVE_KB); }

static void test_n3ds(void) {
    PrBootItem it[I_N];
    PrBootPlan p;
    unsigned i;
    items(it, KB(6000));
    CHECK(pr_boot_plan(it, I_N, budget_of(HEAP_N3DS_KB), &p) == PR_OK, "N3DS plan err %d", p.err);
    for (i = 0; i < I_N; i++) CHECK(p.keep[i] == 1, "N3DS: %s streams", it[i].name);
    CHECK(p.kept_bytes == AUDIO_BYTES + COMMON_BYTES + LOGIC_BYTES + KB(PACKED_KB), "N3DS kept %u", (unsigned)p.kept_bytes);
    printf("romplan N3DS: budget %u KB, all %u items resident, kept %u KB\n", (unsigned)(budget_of(HEAP_N3DS_KB) >> 10), (unsigned)I_N,
           (unsigned)(p.kept_bytes >> 10));
}

static void test_o3ds64(void) {
    PrBootItem it[I_N];
    PrBootPlan p;
    items(it, KB(6000));
    CHECK(pr_boot_plan(it, I_N, budget_of(HEAP_O3DS64_KB), &p) == PR_OK, "64 MB plan err %d", p.err);
    CHECK(p.keep[I_HOT] == 1 && p.keep[I_COMMON] == 1 && p.keep[I_LOGIC] == 1, "64 MB: hot or pinned streams");
    CHECK(p.keep[I_COLD] == 1, "64 MB: cold audio streams (it fits: 13.3 MB of 25.3 MB)");
    CHECK(p.keep[I_PACKED] == 0, "64 MB: packed ROM resident (it must stream)");
    printf("romplan 64 MB: budget %u KB, packed ROM streams, pinned + hot + cold audio resident\n", (unsigned)(budget_of(HEAP_O3DS64_KB) >> 10));
}

static void test_o3ds48(void) {
    PrBootItem it[I_N];
    PrBootPlan p;
    items(it, KB(0));
    CHECK(pr_boot_plan(it, I_N, budget_of(HEAP_O3DS48_KB), &p) == PR_OK, "48 MB plan err %d (hot 0)", p.err);
    CHECK(p.keep[I_COMMON] == 1 && p.keep[I_LOGIC] == 1, "48 MB: pinned streams");
    CHECK(p.keep[I_COLD] == 0, "48 MB: cold audio resident (it must stream)");
    CHECK(p.keep[I_PACKED] == 0, "48 MB: packed ROM resident (it must stream)");

    items(it, KB(HOT_MAX_48_KB));
    CHECK(pr_boot_plan(it, I_N, budget_of(HEAP_O3DS48_KB), &p) == PR_OK, "48 MB plan err %d (hot at the bound)", p.err);
    CHECK(p.keep[I_HOT] == 1 && p.keep[I_COLD] == 0 && p.keep[I_PACKED] == 0, "48 MB at bound: hot kept, cold and packed stream");

    items(it, KB(HOT_MAX_48_KB + 1u));
    CHECK(pr_boot_plan(it, I_N, budget_of(HEAP_O3DS48_KB), &p) == PR_ERR_PINNED, "48 MB over the bound: err %d", p.err);
    CHECK(p.need_bytes == KB(HOT_MAX_48_KB + 1u) + COMMON_BYTES + LOGIC_BYTES - budget_of(HEAP_O3DS48_KB), "48 MB over the bound: short %u", (unsigned)p.need_bytes);
    printf("romplan 48 MB: budget %u KB, packed ROM and cold audio stream; hot audio up to %u KB (OPEN bytes)\n",
           (unsigned)(budget_of(HEAP_O3DS48_KB) >> 10), (unsigned)HOT_MAX_48_KB);
}

/* hot never listed for eviction: a hot item is kept on every budget that plans, and an error names no hot item */
static void test_hot_never_streams(void) {
    PrBootItem it[I_N];
    PrBootPlan p;
    uint32_t b;
    unsigned k;
    for (b = KB(LEAVE_KB); b <= KB(HEAP_N3DS_KB); b += KB(64)) {
        items(it, KB(HOT_MAX_48_KB));
        if (pr_boot_plan(it, I_N, b, &p) == PR_OK) {
            CHECK(p.keep[I_HOT] == 1, "hot streams at budget %u KB", (unsigned)(b >> 10));
        } else {
            CHECK(p.err != PR_OK, "error with ok");
        }
    }
    /* hot alone larger than the budget: PR_ERR_HOT, nothing is kept */
    items(it, KB(HEAP_N3DS_KB));
    CHECK(pr_boot_plan(it, I_N, budget_of(HEAP_O3DS48_KB), &p) == PR_ERR_HOT, "hot alone: err %d", p.err);
    for (k = 0; k < I_N; k++) CHECK(p.keep[k] == 0, "hot alone: keep set after error");
    CHECK(strstr(pr_err_text(p.err), "hot") != NULL, "hot error text");
    /* bad count */
    CHECK(pr_boot_plan(it, PR_BOOT_MAX + 1u, 1u, &p) == PR_ERR_TABLE, "too many items accepted");
}

static void test_piece(void) {
    uint32_t r;
    CHECK(pr_piece_bytes(0) == KB(32), "rate 0 gives %u", (unsigned)pr_piece_bytes(0));
    CHECK(pr_piece_bytes(2621440u) == KB(32), "2.5 MB/s gives %u", (unsigned)pr_piece_bytes(2621440u));
    CHECK(pr_piece_bytes(5242880u) == KB(64), "5 MB/s gives %u", (unsigned)pr_piece_bytes(5242880u));
    CHECK(pr_piece_bytes(13107199u) == KB(128), "just under 12.5 MB/s gives %u", (unsigned)pr_piece_bytes(13107199u));
    CHECK(pr_piece_bytes(13107200u) == KB(256), "12.5 MB/s gives %u", (unsigned)pr_piece_bytes(13107200u));
    CHECK(pr_piece_bytes(0xFFFFFFFFu) == KB(256), "cap: %u", (unsigned)pr_piece_bytes(0xFFFFFFFFu));
    /* sweep: power of two, in range, and one read of it takes at most 20 ms (piece * 50 <= rate) when above the floor */
    for (r = 0; r < 40u * 1024u * 1024u; r += 65537u) {
        uint32_t pc = pr_piece_bytes(r);
        CHECK((pc & (pc - 1u)) == 0u && pc >= KB(32) && pc <= KB(256), "piece %u not a power of two in range at rate %u", (unsigned)pc, (unsigned)r);
        if (pc > KB(32)) CHECK((uint64_t)pc * 50u <= (uint64_t)r, "piece %u over 20 ms at rate %u", (unsigned)pc, (unsigned)r);
    }
}

int main(void) {
    test_n3ds();
    test_o3ds64();
    test_o3ds48();
    test_hot_never_streams();
    test_piece();
    if (fails) { printf("romplan FAILED: %d checks\n", fails); return 1; }
    printf("romplan ok\n");
    return 0;
}
