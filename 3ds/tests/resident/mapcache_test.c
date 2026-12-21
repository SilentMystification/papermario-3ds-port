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

/* BUDGET6: the decode-skip rule of decode_yay0 (pm_map.c, hit branch) on the recorded walk. The stub decode writes pattern(node, i)
 * (the pre-swap bytes); the effects after it are the game's order for a hit: pm_tex_invalidate, then swap_hit_file. The old path
 * always decodes. The new path: the store plan, the neighbour copies committed as the prefetch thread would deliver them, then
 * mc_hit_fill (skip) or decode + mc_hit_keep, then the same effects. Checked: the final bytes of every step equal, and the effect
 * order (invalidate, swap) equal. Decodes differ by design (skipped ones are counted). */
#define EV_DECODE 1
#define EV_INVAL  2
#define EV_SWAP   3
#define MAX_EV (64u * 1024u)
static uint8_t ev_log_old[MAX_EV], ev_log_new[MAX_EV];
static uint32_t ev_n_old, ev_n_new;
static uint32_t decodes_old, decodes_new;
static uint32_t dec_key(uint16_t node) { return 1000u + node; }
static void stub_decode(uint16_t node, uint8_t* dst, uint32_t n) { fresh(node, dst, n); }
static void effects_hit(uint8_t* dst, uint32_t n, uint16_t node, uint8_t* log, uint32_t* ln) {
    uint32_t i;
    (void)node; (void)dst; (void)n;
    log[(*ln)++] = EV_INVAL;
    log[(*ln)++] = EV_SWAP;
    for (i = 0; i < n; i++) dst[i] = (uint8_t)(dst[i] ^ 0x5Au); /* the swap: a byte function of the pre-swap bytes */
}
static int test_decode_rule(void) {
    static McStore s;
    static uint16_t walk[64];
    static uint16_t lcg[200];
    uint16_t cur = 0, nbn, e;
    size_t k, nm = 0, nl;
    uint32_t rng = 4242u, mism = 0, skipped = 0;
    static const char* const mim[] = { "mim_01", "mim_02", "mim_01", "mim_03", "mim_01", "mim_04", "mim_01", "mim_05", "mim_01",
                                       "mim_10", "mim_01", "mim_09", "mim_01", "mim_08", "mim_01", "mim_07", "mim_01", "mim_06", "mim_01" };
    uint32_t plan_b[PR_MAX_MAPS];
    uint32_t heap_kb = O3DS48_HEAP_KB, floor_kb = FLOOR_KB;
    for (k = 0; k < sizeof mim / sizeof mim[0]; k++) {
        int id = pr_map_index(&pr_graph, mim[k]);
        if (id < 0) { CHECK(0, "rule walk map %s", mim[k]); return 0; }
        walk[nm++] = (uint16_t)id;
    }
    for (k = 0; k < sizeof lcg / sizeof lcg[0]; k++) {
        uint16_t nb = (uint16_t)(pr_graph.first[cur + 1] - pr_graph.first[cur]);
        rng = rng * 1664525u + 1013904223u;
        lcg[k] = cur;
        if (nb) { e = pr_graph.first[cur] + (uint16_t)(((rng >> 8) & 0xFFFFu) % nb); cur = pr_graph.edge[e]; }
    }
    for (k = 0; k < PR_MAX_MAPS && k < pr_graph.n; k++) plan_b[k] = pr_graph.bytes[k];
    CHECK(mc_init(&s, &pr_graph, plan_b) == PR_OK, "rule init");
    ev_n_old = ev_n_new = 0;
    for (nl = 0; nl < (nm + sizeof lcg / sizeof lcg[0]); nl++) {
        uint16_t node = nl < nm ? walk[nl] : lcg[nl - nm];
        uint32_t n = pr_graph.bytes[node];
        uint8_t* old_dst = malloc(n);
        uint8_t* new_dst = malloc(n);
        uint32_t ln_old, ln_new, i, j;
        if (!old_dst || !new_dst) { CHECK(0, "rule: no memory"); return 0; }
        /* old path: decode, effects */
        ln_old = ev_n_old;
        stub_decode(node, old_dst, n); decodes_old++; ev_log_old[ev_n_old++] = EV_DECODE;
        effects_hit(old_dst, n, node, ev_log_old, &ev_n_old);
        /* new path: the prefetch delivered the exits' copies (commit), then the plan */
        for (e = pr_graph.first[node]; e < pr_graph.first[node + 1]; e++) {
            nbn = pr_graph.edge[e];
            if (!mc_held(&s, nbn)) {
                uint32_t nb_n = pr_graph.bytes[nbn];
                uint8_t* tmp = malloc(nb_n);
                if (tmp) { stub_decode(nbn, tmp, nb_n); mc_put_keyed(&s, nbn, tmp, nb_n, dec_key(nbn)); free(tmp); }
            }
        }
        if (mc_plan(&s, node, KB(heap_kb), KB(floor_kb)) != PR_OK) mc_clear(&s);
        ln_new = ev_n_new;
        if (mc_hit_fill(&s, node, dec_key(node), new_dst, n)) { skipped++; }
        else { stub_decode(node, new_dst, n); decodes_new++; ev_log_new[ev_n_new++] = EV_DECODE; mc_hit_keep(&s, node, dec_key(node), new_dst, n); }
        effects_hit(new_dst, n, node, ev_log_new, &ev_n_new);
        /* bytes and the effect order (the decode events are not compared: the skip removes them) */
        for (i = 0; i < n; i++) if (old_dst[i] != new_dst[i]) { mism++; break; }
        {
            uint32_t a = ln_old, b = ln_new;
            while (a < ev_n_old && ev_log_old[a] == EV_DECODE) a++;
            while (b < ev_n_new && ev_log_new[b] == EV_DECODE) b++;
            if (ev_n_old - a != ev_n_new - b) mism++;
            else for (j = 0; j < ev_n_old - a; j++) if (ev_log_old[a + j] != ev_log_new[b + j]) { mism++; break; }
        }
        free(old_dst); free(new_dst);
        if (ev_n_old + 4u > MAX_EV || ev_n_new + 4u > MAX_EV) { ev_n_old = ev_n_new = 0; }
    }
    CHECK(mism == 0, "decode rule: %u steps differ from the old path", (unsigned)mism);
    CHECK(skipped > 0, "decode rule: no step was skipped (the rule never ran)");
    printf("mapcache decode rule: %u steps, %u skipped (decode replaced by the copy), %u decodes old, %u new, differences %u\n",
           (unsigned)(nm + sizeof lcg / sizeof lcg[0]), (unsigned)skipped, (unsigned)decodes_old, (unsigned)decodes_new, (unsigned)mism);
    mc_clear(&s);
    return 1;
}

/* BUDGET8: the source order of decode_yay0 (mc_src_fill): each try is a stub that records its call. */
static int calls[8], ncalls;
static int ok_store, ok_pre, ok_dec;
static int t_store(void* c) { (void)c; calls[ncalls++] = 1; return ok_store; }
static int t_pre(void* c) { (void)c; calls[ncalls++] = 2; return ok_pre; }
static int t_shape(void* c) { (void)c; calls[ncalls++] = 3; return 1; }
static int t_dec(void* c) { (void)c; calls[ncalls++] = 4; return ok_dec; }
static int src_case(const char* label, int mch, int shp, int os, int op, int od, int want_src, const int* want, int nwant) {
    int got, i, bad = 0;
    ok_store = os; ok_pre = op; ok_dec = od; ncalls = 0;
    got = mc_src_fill(mch, shp, t_store, t_pre, t_shape, t_dec, NULL);
    CHECK(got == want_src, "src order %s: source %d want %d", label, got, want_src);
    CHECK(ncalls == nwant, "src order %s: %d calls want %d", label, ncalls, nwant);
    for (i = 0; i < nwant && i < ncalls; i++) if (calls[i] != want[i]) bad = 1;
    CHECK(!bad, "src order %s: call order differs", label);
    return 1;
}
static int test_src_order(void) {
    const int a1[] = { 1 }, a2[] = { 1, 2 }, a3[] = { 2, 3 }, a4[] = { 2, 4 }, a5[] = { 1, 2, 4 };
    src_case("store hit", 1, 0, 1, 1, 1, MC_SRC_STORE, a1, 1);
    src_case("store miss, prefetch", 1, 0, 0, 1, 1, MC_SRC_PREFETCH, a2, 2);
    src_case("shape file", 0, 1, 0, 0, 1, MC_SRC_SHAPE, a3, 2);
    src_case("yay0 decode", 0, 0, 0, 0, 1, MC_SRC_DECODE, a4, 2);
    src_case("store miss, prefetch miss, decode", 1, 0, 0, 0, 1, MC_SRC_DECODE, a5, 3);
    src_case("decode fail", 0, 0, 0, 0, 0, MC_SRC_FAIL, a4, 2);
    return 1;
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
    test_decode_rule();
    test_src_order();
    if (fails) { printf("mapcache FAIL: %d checks\n", fails); return 1; }
    printf("mapcache ok\n");
    return 0;
}
