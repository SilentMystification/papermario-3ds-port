/* mapcache_test.c: BUDGET4. The per-map cache store (pm_mapcache.c) on the real exit graph (pm_map_graph_tab.c).
 * The copy bytes stand in for the decoded hit data: pattern(map, i) is the synthetic "fresh decode" (the real Yay0 decode
 * needs the ROM bytes, which a host test does not have). The check is the store rule: mc_get returns the bytes that
 * the fresh decode gives, for the current map (every byte) and its exits (first and last 512 bytes).
 * Walks: the recorded mim_01 walk (19 steps, real exits), an LCG walk over the exits (no division), and the all-map walk.
 * Budgets: O3DS 48 MB (3dsx heap 12936 KB, reserve floor 3458 KB) and N3DS (heap 90760 KB). Prints "mapcache ok".
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pm_mapcache.h"

extern const PrGraph pr_graph;

static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define KB(x) ((uint32_t)(x) * 1024u)
#define O3DS48_HEAP_KB 12936u
#define N3DS_HEAP_KB   90760u
#define FLOOR_KB       3458u

static uint8_t pattern(uint16_t m, uint32_t i) { return (uint8_t)((m * 131u + i * 7u + (i >> 8)) & 0xFFu); }

static void fresh(uint16_t m, uint8_t* out, uint32_t n) {
    uint32_t i;
    for (i = 0; i < n; i++) out[i] = pattern(m, i);
}

/* checks the held copy of m against a fresh decode: all bytes when full, else the first and last 512 bytes */
static int same_as_fresh(const McStore* s, uint16_t m, int full) {
    uint32_t n = pr_graph.bytes[m], i, lo, hi;
    const uint8_t* c = mc_get(s, m, n);
    if (!c) return 0;
    if (full) {
        for (i = 0; i < n; i++) if (c[i] != pattern(m, i)) return 0;
        return 1;
    }
    for (i = 0; i < n && i < 512u; i++) if (c[i] != pattern(m, i)) return 0;
    lo = n > 512u ? n - 512u : 0;
    for (hi = lo; hi < n; hi++) if (c[hi] != pattern(m, hi)) return 0;
    return 1;
}

static uint32_t plan_bytes[PR_MAX_MAPS];

static int is_nb(uint16_t a, uint16_t b) {
    uint16_t e;
    if (a == b) return 1;
    for (e = pr_graph.first[a]; e < pr_graph.first[a + 1]; e++) if (pr_graph.edge[e] == b) return 1;
    return 0;
}

/* one map change: plan, fill the load list with fresh decodes, check the must-have set and the bytes */
static int step(McStore* s, uint16_t cur, uint32_t heap_kb, uint32_t* evicts, uint32_t* loads) {
    uint16_t k, m, e;
    uint8_t* buf;
    uint32_t n;
    int err = mc_plan(s, cur, KB(heap_kb), KB(FLOOR_KB));
    if (err != PR_OK) { CHECK(0, "plan err %d at map %u", err, (unsigned)cur); return 0; }
    *evicts += s->last.n_evict;
    for (k = 0; k < s->last.n_evict; k++) {
        m = s->last.evict[k];
        CHECK(m != cur && !is_nb(cur, m), "evicted must-have map %u at map %u", (unsigned)m, (unsigned)cur);
    }
    for (k = 0; k < s->last.n_load; k++) {
        m = s->last.load[k];
        n = pr_graph.bytes[m];
        buf = malloc(n);
        if (!buf) { CHECK(0, "no memory for map %u", (unsigned)m); return 0; }
        fresh(m, buf, n);
        CHECK(mc_put(s, m, buf, n) == PR_OK, "put refused for map %u (held %u budget %u)", (unsigned)m, (unsigned)s->held_bytes, (unsigned)s->budget);
        free(buf);
        *loads += 1;
    }
    CHECK(s->held_bytes <= s->budget || s->budget == 0, "held %u over budget %u", (unsigned)s->held_bytes, (unsigned)s->budget);
    CHECK(same_as_fresh(s, cur, 1), "current map %u bytes differ from a fresh decode", (unsigned)cur);
    for (e = pr_graph.first[cur]; e < pr_graph.first[cur + 1]; e++) {
        uint16_t nb = pr_graph.edge[e];
        CHECK(same_as_fresh(s, nb, 0), "exit %u of map %u bytes differ from a fresh decode", (unsigned)nb, (unsigned)cur);
    }
    return 1;
}

static void run_walk(const char* label, uint32_t heap_kb, const uint16_t* walk, size_t n) {
    static McStore s;
    size_t k;
    uint32_t evicts = 0, loads = 0, held_max = 0;
    CHECK(mc_init(&s, &pr_graph, plan_bytes) == PR_OK, "%s: init", label);
    for (k = 0; k < n; k++) {
        if (!step(&s, walk[k], heap_kb, &evicts, &loads)) break;
        if (s.held_bytes > held_max) held_max = s.held_bytes;
    }
    printf("mapcache %s: %u steps, %u loads, %u evictions, held max %u KB of budget %u KB\n", label, (unsigned)n,
           (unsigned)loads, (unsigned)evicts, (unsigned)(held_max >> 10), (unsigned)(s.budget >> 10));
    mc_clear(&s);
}

int main(void) {
    static const char* const mim[] = { "mim_01", "mim_02", "mim_01", "mim_03", "mim_01", "mim_04", "mim_01", "mim_05", "mim_01",
                                       "mim_10", "mim_01", "mim_09", "mim_01", "mim_08", "mim_01", "mim_07", "mim_01", "mim_06", "mim_01" };
    static uint16_t walk[PR_MAX_MAPS * 2];
    static uint16_t lcg[600];
    static uint16_t all[PR_MAX_MAPS];
    static McStore n3;
    size_t k, nm = sizeof mim / sizeof mim[0];
    uint32_t rng = 987654u, mx = 0, ev = 0, ld = 0;
    uint16_t cur = 0, m;
    uint32_t i;

    for (i = 0; i < pr_graph.n; i++) plan_bytes[i] = pr_graph.bytes[i];
    CHECK(pr_graph.n == 489, "graph size %u", (unsigned)pr_graph.n);
    for (k = 0; k < nm; k++) {
        int id = pr_map_index(&pr_graph, mim[k]);
        CHECK(id >= 0, "recorded walk map %s not in the graph", mim[k]);
        walk[k] = (uint16_t)(id < 0 ? 0 : id);
    }
    for (k = 1; k < nm; k++) CHECK(is_nb(walk[k - 1], walk[k]), "recorded walk step %u is not an exit", (unsigned)k);

    /* the largest must-have set (a map and its exits, on disk bytes) against the 48 MB budget */
    for (m = 0; m < pr_graph.n; m++) {
        uint32_t t = pr_graph.bytes[m], e;
        for (e = pr_graph.first[m]; e < pr_graph.first[m + 1]; e++) t += pr_graph.bytes[pr_graph.edge[e]];
        if (t > mx) mx = t;
    }
    CHECK(mx <= KB(O3DS48_HEAP_KB - FLOOR_KB), "largest must-have set %u KB over the 48 MB budget", (unsigned)(mx >> 10));

    run_walk("O3DS 48 MB recorded walk", O3DS48_HEAP_KB, walk, nm);

    /* LCG walk over the exits: pick = (rng >> 8) mod degree, the mask-free mod is a loop-free table of the degree */
    for (k = 0; k < sizeof lcg / sizeof lcg[0]; k++) {
        uint16_t nb = (uint16_t)(pr_graph.first[cur + 1] - pr_graph.first[cur]), e;
        rng = rng * 1664525u + 1013904223u;
        lcg[k] = cur;
        if (nb == 0) continue;
        e = pr_graph.first[cur] + (uint16_t)(((rng >> 8) & 0xFFFFu) % nb);
        cur = pr_graph.edge[e];
    }
    run_walk("O3DS 48 MB LCG walk", O3DS48_HEAP_KB, lcg, sizeof lcg / sizeof lcg[0]);
    /* tight: heap floor + 1536 KB, so the budget is 1536 KB (the largest must-have set is 719 KB): the walk must evict */
    run_walk("tight 1.5 MB LCG walk", FLOOR_KB + 1536u, lcg, sizeof lcg / sizeof lcg[0]);

    /* N3DS: the budget holds every map, so the all-map walk evicts nothing and every copy stays */
    for (i = 0; i < pr_graph.n; i++) all[i] = (uint16_t)i;
    CHECK(mc_init(&n3, &pr_graph, plan_bytes) == PR_OK, "N3DS init");
    for (k = 0; k < pr_graph.n; k++) {
        if (!step(&n3, all[k], N3DS_HEAP_KB, &ev, &ld)) break;
    }
    CHECK(ev == 0, "N3DS evicted %u copies", (unsigned)ev);
    for (m = 0; m < pr_graph.n; m++) CHECK(mc_get(&n3, m, pr_graph.bytes[m]) != NULL, "N3DS map %u not held", (unsigned)m);
    printf("mapcache N3DS all-map walk: %u maps, %u loads, %u evictions, held %u KB\n", (unsigned)pr_graph.n, (unsigned)ld, (unsigned)ev, (unsigned)(n3.held_bytes >> 10));
    mc_clear(&n3);
    (void)walk;
    if (fails) { printf("mapcache FAIL: %d checks\n", fails); return 1; }
    printf("mapcache ok\n");
    return 0;
}
