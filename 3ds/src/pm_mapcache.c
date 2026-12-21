/* pm_mapcache.c: per-map cache store (BUDGET4). See pm_mapcache.h. Pure C: malloc/free and pm_resident only. */
#include <stdlib.h>
#include <string.h>

#include "pm_mapcache.h"

int mc_init(McStore* s, const PrGraph* g, const uint32_t* plan_bytes) {
    uint16_t i;
    if (!g || !plan_bytes || g->n > PR_MAX_MAPS) return PR_ERR_TABLE;
    memset(s, 0, sizeof *s);
    pr_init(&s->plan, g);
    for (i = 0; i < g->n; i++) {
        if (pr_add(&s->plan, i, plan_bytes[i], PR_MAP, i) != PR_OK) return PR_ERR_TABLE;
    }
    return PR_OK;
}

int mc_plan(McStore* s, uint16_t map, uint32_t heap_free, uint32_t reserve_floor) {
    PrBudget b;
    uint16_t i, k;
    b.heap_free = heap_free;
    b.reserve_floor = reserve_floor;
    /* the held set is the loaded set of the plan: map i is loaded while data[i] is held */
    for (i = 0; i < s->plan.n_res; i++) s->plan.res[i].loaded = s->data[s->plan.res[i].id] != NULL; /* id == index */
    pr_plan_for_map(&s->plan, map, &b, &s->last);
    s->budget = (uint32_t)pr_budget_bytes(&b);
    if (s->last.err != PR_OK) return s->last.err;
    for (k = 0; k < s->last.n_evict; k++) {
        uint16_t id = s->last.evict[k];
        if (s->data[id]) {
            s->held_bytes -= s->size[id];
            free(s->data[id]);
            s->data[id] = NULL;
            s->size[id] = 0;
            s->key[id] = 0u;
        }
        pr_set_loaded(&s->plan, id, 0);
    }
    return PR_OK;
}

int mc_put(McStore* s, uint16_t map, const uint8_t* src, uint32_t n) {
    return mc_put_keyed(s, map, src, n, 0u);
}

int mc_put_keyed(McStore* s, uint16_t map, const uint8_t* src, uint32_t n, uint32_t key) {
    uint8_t* copy;
    if (map >= s->plan.g->n || !src || n == 0) return PR_ERR_TABLE;
    if (s->data[map]) { /* replace: the same map loaded again */
        s->held_bytes -= s->size[map];
        free(s->data[map]);
        s->data[map] = NULL;
        s->size[map] = 0;
        s->key[map] = 0u;
    }
    if (s->held_bytes + n > s->budget) return PR_ERR_MANDATORY; /* refused: the caller keeps the decode it has */
    copy = malloc(n);
    if (!copy) return PR_ERR_MANDATORY;
    memcpy(copy, src, n);
    s->data[map] = copy;
    s->size[map] = n;
    s->key[map] = key;
    s->held_bytes += n;
    pr_set_loaded(&s->plan, map, 1);
    return PR_OK;
}

const uint8_t* mc_get(const McStore* s, uint16_t map, uint32_t n) {
    if (map >= s->plan.g->n || !s->data[map] || s->size[map] != n) return NULL;
    return s->data[map];
}

void mc_clear(McStore* s) {
    uint16_t i;
    for (i = 0; i < s->plan.g->n; i++) {
        free(s->data[i]);
        s->data[i] = NULL;
        s->size[i] = 0;
        s->key[i] = 0u;
    }
    s->held_bytes = 0;
}

int mc_held(const McStore* s, uint16_t map) {
    return map < s->plan.g->n && s->data[map] != NULL;
}

int mc_hit_fill(const McStore* s, uint16_t map, uint32_t key, uint8_t* dst, uint32_t n) {
    if (map >= s->plan.g->n || !s->data[map] || s->size[map] != n || s->key[map] != key || !dst || !key) return 0;
    memcpy(dst, s->data[map], n);
    return 1;
}

int mc_hit_keep(McStore* s, uint16_t map, uint32_t key, const uint8_t* decoded, uint32_t n) {
    if (map >= s->plan.g->n || !key || !decoded || s->data[map]) return 0;
    return mc_put_keyed(s, map, decoded, n, key) == PR_OK;
}

/* BUDGET8: the source order (see pm_mapcache.h) */
int mc_src_fill(int mch, int shp, McTry store, McTry prefetch, McTry shape, McTry decode, void* ctx) {
    if (mch && store(ctx)) return MC_SRC_STORE;
    if (prefetch(ctx)) return MC_SRC_PREFETCH;
    if (shp) { shape(ctx); return MC_SRC_SHAPE; }
    return decode(ctx) ? MC_SRC_DECODE : MC_SRC_FAIL;
}
