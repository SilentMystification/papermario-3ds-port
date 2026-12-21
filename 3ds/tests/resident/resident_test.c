/* resident_test.c: host unit for pm_resident (BUDGET1 step 1). Prints "resident ok" or the failing checks.
 * Inputs: the generated map graph (pm_map_graph_tab.c, FACT exit edges and shape bytes), and sizes from the census
 * (residency_census.txt: FACT lines in the census output named in each comment). No game code is linked.
 */
#include <stdio.h>
#include <string.h>

#include "pm_resident.h"

extern const PrGraph pr_graph;

static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* FACT (census 7b/6): 1024-byte KB; sizes in bytes */
#define KB(x) ((uint32_t)(x) * 1024u)
#define AUDIO_BYTES  10786242u   /* census (4) total audio */
#define COMMON_BYTES 2578886u    /* census (6) UI and common assets */
#define LOGIC_BYTES  276517u     /* census (6) world logic objects */
#define BATTLE_BYTES 1401623u    /* census (6) battle common objects, CACHE class here */
#define PACKED_BYTES KB(25747)   /* census (7) packed ROM on the heap, rom_remap.h PM_ROM_PACKED */
#define LEAVE_KB     3458u       /* census (7) pm_os.c:314 leave */
#define O3DS48_HEAP_KB 12936u    /* census (7) CASE O3DS 3dsx heap */
#define O3DS64_HEAP_KB 29320u    /* census (7) CASE O3DS CIA heap */
#define N3DS_HEAP_KB   90760u    /* census (7) CASE N3DS heap */

#define ID_AUDIO   1
#define ID_COMMON  2
#define ID_LOGIC   3
#define ID_PACKED  4
#define ID_BATTLE  5
#define ID_MAP(m)  (1000 + (m))

/* recorded walk: mim_01 hub, every step is one exit (checked against the graph in walk_ok) */
static const char* const walk_mim[] = {
    "mim_01", "mim_02", "mim_01", "mim_03", "mim_01", "mim_04", "mim_01", "mim_05", "mim_01",
    "mim_10", "mim_01", "mim_09", "mim_01", "mim_08", "mim_01", "mim_07", "mim_01", "mim_06", "mim_01"
};

static int is_nb(uint16_t a, uint16_t b) {
    uint16_t e;
    if (a == b) return 1;
    for (e = pr_graph.first[a]; e < pr_graph.first[a + 1]; e++) {
        if (pr_graph.edge[e] == b) return 1;
    }
    return 0;
}

static void setup(PrState* s, int packed) {
    uint16_t m;
    pr_init(s, &pr_graph);
    CHECK(pr_add(s, ID_AUDIO, AUDIO_BYTES, PR_PINNED, PR_NO_OWNER) == PR_OK, "add audio");
    CHECK(pr_add(s, ID_COMMON, COMMON_BYTES, PR_PINNED, PR_NO_OWNER) == PR_OK, "add common");
    CHECK(pr_add(s, ID_LOGIC, LOGIC_BYTES, PR_PINNED, PR_NO_OWNER) == PR_OK, "add logic");
    if (packed) CHECK(pr_add(s, ID_PACKED, PACKED_BYTES, PR_PINNED, PR_NO_OWNER) == PR_OK, "add packed");
    CHECK(pr_add(s, ID_BATTLE, BATTLE_BYTES, PR_CACHE, PR_NO_OWNER) == PR_OK, "add battle");
    for (m = 0; m < pr_graph.n; m++) {
        CHECK(pr_add(s, (uint16_t)ID_MAP(m), pr_graph.bytes[m], PR_MAP, m) == PR_OK, "add map %u", (unsigned)m);
    }
}

static uint32_t loaded_bytes(const PrState* s) {
    uint32_t sum = 0;
    uint16_t i;
    for (i = 0; i < s->n_res; i++) if (s->res[i].loaded) sum += s->res[i].bytes;
    return sum;
}

static void apply(PrState* s, const PrPlan* p) {
    uint16_t i;
    for (i = 0; i < p->n_load; i++) pr_set_loaded(s, p->load[i], 1);
    for (i = 0; i < p->n_evict; i++) pr_set_loaded(s, p->evict[i], 0);
}

static int same_plan(const PrPlan* a, const PrPlan* b) {
    return memcmp(a, b, sizeof *a) == 0;
}

/* a walk over map indices with the streamed items removed; checks the must-have set and the budget at each step.
 * check_edges: each step must be one exit of the graph (the recorded mim_01 walk). */
static int walk_check(PrState* s, const PrBudget* b, const uint16_t* walk, size_t n, int check_edges, int* saw_evict) {
    size_t k;
    int ok = 1;
    for (k = 0; k < n; k++) {
        PrPlan p;
        uint16_t m, i, cur = walk[k];
        if (check_edges && k > 0) CHECK(is_nb(walk[k - 1], cur), "walk step %u -> %u is not an exit", (unsigned)walk[k - 1], (unsigned)cur);
        pr_plan_for_map(s, cur, b, &p);
        if (p.err != PR_OK) { CHECK(0, "plan at map %u err %d", (unsigned)cur, p.err); return 0; }
        if (p.n_evict > 0) *saw_evict = 1;
        apply(s, &p);
        pr_touch(s, ID_MAP(cur));
        /* must-have: pinned and current + neighbours are loaded */
        for (i = 0; i < s->n_res; i++) {
            const PrRes* r = &s->res[i];
            if (r->cls == PR_PINNED) CHECK(r->loaded, "pinned id %u not loaded at map %u", (unsigned)r->id, (unsigned)cur);
            if (r->cls == PR_MAP) {
                m = r->owner;
                if (is_nb(cur, m)) CHECK(r->loaded, "map id %u (map %u) not loaded at map %u", (unsigned)r->id, (unsigned)m, (unsigned)cur);
            }
        }
        CHECK(loaded_bytes(s) <= pr_budget_bytes(b), "loaded %u > budget %u at map %u", (unsigned)loaded_bytes(s), (unsigned)pr_budget_bytes(b), (unsigned)cur);
        if (!ok) break;
    }
    return ok;
}

static uint16_t mim_walk[sizeof walk_mim / sizeof walk_mim[0]];
static uint16_t all_walk[PR_MAX_MAPS];

static void make_walks(void) {
    size_t k;
    for (k = 0; k < sizeof walk_mim / sizeof walk_mim[0]; k++) {
        int m = pr_map_index(&pr_graph, walk_mim[k]);
        CHECK(m >= 0, "walk map %s not in table", walk_mim[k]);
        mim_walk[k] = (uint16_t)(m < 0 ? 0 : m);
    }
    for (k = 0; k < pr_graph.n; k++) all_walk[k] = (uint16_t)k;
}

static void test_n3ds(void) {
    static PrState s;
    PrBudget b = { KB(N3DS_HEAP_KB), KB(LEAVE_KB) };
    PrPlan p;
    uint16_t m;
    int steps = 0, evicted = 0;
    setup(&s, 1);
    for (m = 0; m < pr_graph.n; m++) {
        pr_plan_for_map(&s, m, &b, &p);
        CHECK(p.err == PR_OK, "N3DS err %d at map %u", p.err, (unsigned)m);
        CHECK(p.n_evict == 0, "N3DS evicted %u at map %u", (unsigned)p.n_evict, (unsigned)m);
        apply(&s, &p);
        pr_touch(&s, ID_MAP(m));
        steps++;
    }
    evicted = 0;
    {
        uint16_t i;
        for (i = 0; i < s.n_res; i++) if (!s.res[i].loaded) evicted++;
    }
    CHECK(evicted == 0, "N3DS: %d resources not loaded after the walk", evicted);
    CHECK(loaded_bytes(&s) <= pr_budget_bytes(&b), "N3DS loaded over budget");
    printf("resident N3DS: %d steps, budget %u KB, all %u resources resident, total %u KB\n", steps,
           (unsigned)(pr_budget_bytes(&b) >> 10), (unsigned)s.n_res, (unsigned)(loaded_bytes(&s) >> 10));
}

/* O3DS: the packed ROM and the audio are the streamed items; the census says the 48 MB heap has no room for them */
static void test_o3ds(const char* label, uint32_t heap_kb, unsigned want_n) {
    static PrState s;
    PrBudget b = { KB(heap_kb), KB(LEAVE_KB) };
    PrPlan p;
    int saw_evict = 0;
    uint16_t i;
    setup(&s, 1);
    pr_plan_for_map(&s, 0, &b, &p);
    CHECK(p.err == PR_ERR_PINNED, "%s: expected PR_ERR_PINNED, got %d", label, p.err);
    CHECK(strstr(pr_err_text(p.err), "must stream") != NULL, "%s: error text", label);
    CHECK(p.n_stream == want_n && p.stream[0] == ID_PACKED, "%s: stream list n=%u", label, (unsigned)p.n_stream);
    if (want_n == 2) CHECK(p.stream[1] == ID_AUDIO, "%s: second stream item", label);
    printf("resident %s: %s; must stream %u item(s):", label, pr_err_text(p.err), (unsigned)p.n_stream);
    for (i = 0; i < p.n_stream; i++) {
        const char* nm = p.stream[i] == ID_PACKED ? "packed-rom" : p.stream[i] == ID_AUDIO ? "audio" : "other";
        printf(" %s", nm);
    }
    printf(" (short %u KB)\n", (unsigned)(p.need_bytes >> 10));
    /* the caller streams the listed items (removes them from the resident table), then the walk must hold */
    for (i = 0; i < p.n_stream; i++) CHECK(pr_remove(&s, p.stream[i]) == PR_OK, "%s: remove streamed id", label);
    CHECK(walk_check(&s, &b, mim_walk, sizeof walk_mim / sizeof walk_mim[0], 1, &saw_evict), "%s: mim walk failed", label);
    printf("resident %s after stream: mim_01 walk of %u steps keeps current + neighbours\n", label,
           (unsigned)(sizeof walk_mim / sizeof walk_mim[0]));
    /* the whole graph in index order: each map becomes current once, so the budget must evict */
    pr_init(&s, &pr_graph);
    setup(&s, 1);
    for (i = 0; i < p.n_stream; i++) CHECK(pr_remove(&s, p.stream[i]) == PR_OK, "%s: remove streamed id (all walk)", label);
    CHECK(walk_check(&s, &b, all_walk, pr_graph.n, 0, &saw_evict), "%s: all-map walk failed", label);
    CHECK(saw_evict, "%s: expected some eviction on the all-map walk", label);
    printf("resident %s all-map walk of %u maps: current + neighbours resident at every step, eviction %s\n", label,
           (unsigned)pr_graph.n, saw_evict ? "used" : "not used");
}

/* a small path graph 0-1-2-3-4 for the eviction order and LRU checks (not the game table) */
static const char* const path_names[5] = { "p0", "p1", "p2", "p3", "p4" };
static const uint32_t path_bytes[5] = { 0, 0, 0, 0, 0 };
static const uint8_t path_flags[5] = { 0, 0, 0, 0, 0 };
static const uint16_t path_first[6] = { 0, 1, 3, 5, 7, 8 };
static const uint16_t path_edge[8] = { 1, 0, 2, 1, 3, 2, 4, 3 };
static const PrGraph path_g = { 5, path_names, path_bytes, path_flags, path_first, path_edge };

static void test_order(void) {
    static PrState s;
    PrBudget b;
    PrPlan p;
    uint16_t i;
    /* cache items, 100 bytes each, one per map: all loaded at cur = 0 with budget 350: keep 0,1,2; evict 4 then 3 */
    pr_init(&s, &path_g);
    for (i = 0; i < 5; i++) CHECK(pr_add(&s, (uint16_t)(10 + i), 100, PR_CACHE, i) == PR_OK, "order add");
    for (i = 0; i < 5; i++) pr_set_loaded(&s, (uint16_t)(10 + i), 1);
    b.heap_free = 350; b.reserve_floor = 0;
    pr_plan_for_map(&s, 0, &b, &p);
    CHECK(p.err == PR_OK, "order err");
    CHECK(p.n_evict == 2 && p.evict[0] == 14 && p.evict[1] == 13, "order: evict n=%u first=%u", (unsigned)p.n_evict, (unsigned)p.evict[0]);
    CHECK(p.n_load == 0, "order: nothing to load");
    CHECK(p.kept_bytes == 300, "order: kept %u", (unsigned)p.kept_bytes);

    /* LRU: cur = 2, 0 touched first (old), 4 touched later (recent): with 400 bytes keep 2,1,3,4 and evict 0 */
    pr_init(&s, &path_g);
    for (i = 0; i < 5; i++) CHECK(pr_add(&s, (uint16_t)(10 + i), 100, PR_CACHE, i) == PR_OK, "lru add");
    for (i = 0; i < 5; i++) pr_set_loaded(&s, (uint16_t)(10 + i), 1);
    pr_touch(&s, 10);
    pr_touch(&s, 14);
    b.heap_free = 400;
    pr_plan_for_map(&s, 2, &b, &p);
    CHECK(p.err == PR_OK, "lru err");
    CHECK(p.n_evict == 1 && p.evict[0] == 10, "lru: evict n=%u first=%u (want 10)", (unsigned)p.n_evict, (unsigned)p.evict[0]);
    CHECK(p.kept_bytes == 400, "lru: kept %u", (unsigned)p.kept_bytes);

    /* mandatory failure: a MAP item at distance 0 larger than the budget */
    pr_init(&s, &path_g);
    CHECK(pr_add(&s, 20, 500, PR_MAP, 0) == PR_OK, "mand add");
    b.heap_free = 400;
    pr_plan_for_map(&s, 0, &b, &p);
    CHECK(p.err == PR_ERR_MANDATORY && p.need_bytes == 100, "mandatory: err %d need %u", p.err, (unsigned)p.need_bytes);

    /* zero budget: the pinned error with an empty pinned set does not fire; a cache item is simply evicted */
    pr_init(&s, &path_g);
    CHECK(pr_add(&s, 30, 10, PR_CACHE, 0) == PR_OK, "zero add");
    pr_set_loaded(&s, 30, 1);
    b.heap_free = 0; b.reserve_floor = 5;
    pr_plan_for_map(&s, 0, &b, &p);
    CHECK(p.err == PR_OK && p.budget_bytes == 0 && p.n_evict == 1 && p.evict[0] == 30, "zero budget: err %d evict %u", p.err, (unsigned)p.n_evict);
}

/* BUDGET2: a hot item is never evicted. Path graph: the hot item sits on the farthest map (4) and is never touched,
 * so it ranks last in keep order; with 250 bytes for 300 bytes of loaded items the plan must still keep it. */
static void test_hot_order(void) {
    static PrState s;
    PrBudget b;
    PrPlan p;
    uint16_t i, k;
    pr_init(&s, &path_g);
    CHECK(pr_add(&s, 40, 100, PR_HOT, 4) == PR_OK, "hot add");
    CHECK(pr_add(&s, 41, 100, PR_CACHE, 0) == PR_OK, "hot cache add 0");
    CHECK(pr_add(&s, 42, 100, PR_CACHE, 1) == PR_OK, "hot cache add 1");
    for (i = 0; i < 3; i++) pr_set_loaded(&s, (uint16_t)(40 + i), 1);
    b.heap_free = 250; b.reserve_floor = 0;
    pr_plan_for_map(&s, 0, &b, &p);
    CHECK(p.err == PR_OK, "hot order err %d", p.err);
    for (k = 0; k < p.n_evict; k++) CHECK(p.evict[k] != 40, "hot id 40 in the evict list");
    CHECK(p.n_evict == 1 && p.evict[0] == 42, "hot order: evict n=%u first=%u (want 42)", (unsigned)p.n_evict, (unsigned)p.evict[0]);

    /* hot alone larger than the budget: PR_ERR_HOT, nothing streams */
    pr_init(&s, &path_g);
    CHECK(pr_add(&s, 43, 500, PR_HOT, 0) == PR_OK, "hot big add");
    CHECK(pr_add(&s, 44, 10, PR_PINNED, PR_NO_OWNER) == PR_OK, "hot pinned add");
    b.heap_free = 400;
    pr_plan_for_map(&s, 0, &b, &p);
    CHECK(p.err == PR_ERR_HOT && p.need_bytes == 100 && p.n_stream == 0, "hot big: err %d need %u stream %u", p.err, (unsigned)p.need_bytes, (unsigned)p.n_stream);
    CHECK(strstr(pr_err_text(p.err), "hot") != NULL, "hot error text");

    /* pinned + hot over the budget: the pinned item streams, the hot item stays */
    pr_init(&s, &path_g);
    CHECK(pr_add(&s, 45, 300, PR_HOT, 0) == PR_OK, "hot2 add");
    CHECK(pr_add(&s, 46, 200, PR_PINNED, PR_NO_OWNER) == PR_OK, "hot2 pinned add");
    b.heap_free = 400;
    pr_plan_for_map(&s, 0, &b, &p);
    CHECK(p.err == PR_ERR_PINNED && p.n_stream == 1 && p.stream[0] == 46, "hot2: err %d stream %u", p.err, (unsigned)p.n_stream);
}

/* BUDGET2: long walk on the game graph. A hot item (synthetic size, the policy test only) is loaded at the start and
 * must stay loaded and out of every evict list for 4000 steps of a deterministic walk over the exits, with a budget
 * tight enough that eviction happens. The walk picks an exit by an LCG and a mask (no division). */
#define HOT_TEST_BYTES KB(2048)
static void test_hot_long_walk(void) {
    static PrState s;
    /* budget 16384 KB: pinned + hot is about 15369 KB, so about 1 MB is left for the maps and forces eviction */
    PrBudget b = { KB(O3DS64_HEAP_KB), KB(O3DS64_HEAP_KB) - KB(16384u) };
    PrPlan p;
    uint32_t rng = 12345u, step, pick;
    uint16_t cur = 0, e, i, k, nb, m;
    int saw_evict = 0, hot_out = 0, hot_missing = 0;
    /* the 64 MB case: the packed ROM streams (removed from the table), the rest is pinned, the maps share the budget */
    setup(&s, 1);
    CHECK(pr_remove(&s, ID_PACKED) == PR_OK, "hot long: remove packed");
    CHECK(pr_add(&s, 50, HOT_TEST_BYTES, PR_HOT, PR_NO_OWNER) == PR_OK, "hot long add");
    pr_set_loaded(&s, 50, 1);
    for (step = 0; step < 4000u; step++) {
        pr_plan_for_map(&s, cur, &b, &p);
        if (p.err != PR_OK) { CHECK(p.err == PR_OK, "hot long plan err %d at step %u", p.err, (unsigned)step); break; }
        for (k = 0; k < p.n_evict; k++) if (p.evict[k] == 50) hot_out++;
        if (p.n_evict > 0) saw_evict = 1;
        apply(&s, &p);
        pr_touch(&s, ID_MAP(cur));
        for (i = 0; i < s.n_res; i++) if (s.res[i].id == 50 && !s.res[i].loaded) hot_missing++;
        CHECK(loaded_bytes(&s) <= pr_budget_bytes(&b), "hot long: over budget at step %u", (unsigned)step);
        /* next map: a deterministic exit of cur (LCG, mask by degree) */
        rng = rng * 1664525u + 1013904223u;
        nb = (uint16_t)(pr_graph.first[cur + 1] - pr_graph.first[cur]);
        if (nb == 0) { cur = (uint16_t)((rng >> 8) % pr_graph.n); continue; }
        pick = (rng >> 8) % nb;
        e = pr_graph.first[cur] + (uint16_t)pick;
        m = pr_graph.edge[e];
        cur = m;
    }
    CHECK(hot_out == 0, "hot long: hot item listed for eviction %d times", hot_out);
    CHECK(hot_missing == 0, "hot long: hot item not loaded %d times", hot_missing);
    CHECK(saw_evict, "hot long: no eviction happened (budget too loose for the test)");
    printf("resident hot long walk: 4000 steps, hot item kept at every step, eviction %s\n", saw_evict ? "used" : "not used");
}

static void test_determinism(void) {
    static PrState a, c;
    static PrPlan pa[64], pc[64];
    PrBudget b = { KB(O3DS64_HEAP_KB), KB(LEAVE_KB) };
    size_t k;
    setup(&a, 0);
    setup(&c, 0);
    for (k = 0; k < sizeof walk_mim / sizeof walk_mim[0]; k++) {
        int m = pr_map_index(&pr_graph, walk_mim[k]);
        pr_plan_for_map(&a, (uint16_t)m, &b, &pa[k]);
        apply(&a, &pa[k]);
        pr_touch(&a, ID_MAP((uint16_t)m));
    }
    for (k = 0; k < sizeof walk_mim / sizeof walk_mim[0]; k++) {
        int m = pr_map_index(&pr_graph, walk_mim[k]);
        pr_plan_for_map(&c, (uint16_t)m, &b, &pc[k]);
        apply(&c, &pc[k]);
        pr_touch(&c, ID_MAP((uint16_t)m));
    }
    for (k = 0; k < sizeof walk_mim / sizeof walk_mim[0]; k++) {
        CHECK(same_plan(&pa[k], &pc[k]), "determinism: plan %u differs", (unsigned)k);
    }
    printf("resident determinism: %u plans equal on a repeated walk\n", (unsigned)(sizeof walk_mim / sizeof walk_mim[0]));
}

static void test_table(void) {
    CHECK(pr_map_index(&pr_graph, "mim_01") >= 0, "mim_01 in table");
    CHECK(pr_map_index(&pr_graph, "no_such") < 0, "unknown map index");
    CHECK(pr_graph.n == 489, "map count %u", (unsigned)pr_graph.n);
    CHECK(pr_budget_bytes(&(PrBudget){ 10, 20 }) == 0, "budget floor");
    CHECK(pr_budget_bytes(&(PrBudget){ 30, 20 }) == 10, "budget diff");
}

int main(void) {
    /* the 48 MB case must stream the packed ROM and the audio; the 64 MB case must stream the packed ROM only */
    test_table();
    make_walks();
    test_n3ds();
    test_o3ds("O3DS 3dsx 48 MB", O3DS48_HEAP_KB, 2);
    test_o3ds("O3DS CIA 64 MB", O3DS64_HEAP_KB, 1);
    test_order();
    test_determinism();
    test_hot_order();
    test_hot_long_walk();
    if (fails) { printf("resident FAIL: %d checks\n", fails); return 1; }
    printf("resident ok\n");
    return 0;
}
