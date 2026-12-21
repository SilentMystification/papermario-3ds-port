/* pm_resident.c: residency planner (BUDGET1 step 1). See pm_resident.h for the policy.
 * Pure C: no game headers, no malloc, no division. Sorts are insertion sorts over the caller's arrays
 * (a few hundred items, run once per map change). Every order has an id tie-break, so one walk gives one plan.
 */
#include <string.h>

#include "pm_resident.h"

static uint32_t dist_of(const PrState* s, const PrRes* r) {
    if (r->owner == PR_NO_OWNER || r->owner >= s->g->n) return PR_FAR;
    return s->dist[r->owner];
}

/* keep rank: nearer first, then more recently touched, then lower id. */
static int rank_before(const PrState* s, uint16_t a, uint16_t b) {
    const PrRes* ra = &s->res[a];
    const PrRes* rb = &s->res[b];
    uint32_t da = dist_of(s, ra), db = dist_of(s, rb);
    if (da != db) return da < db;
    if (ra->lru != rb->lru) return ra->lru > rb->lru;
    return ra->id < rb->id;
}

/* stream rank: largest first, then lower id. */
static int stream_before(const PrState* s, uint16_t a, uint16_t b) {
    const PrRes* ra = &s->res[a];
    const PrRes* rb = &s->res[b];
    if (ra->bytes != rb->bytes) return ra->bytes > rb->bytes;
    return ra->id < rb->id;
}

static void sort_ord(PrState* s, uint16_t n, int (*before)(const PrState*, uint16_t, uint16_t)) {
    uint16_t i, j, v;
    for (i = 1; i < n; i++) {
        v = s->ord[i];
        j = i;
        while (j > 0 && before(s, v, s->ord[j - 1])) {
            s->ord[j] = s->ord[j - 1];
            j--;
        }
        s->ord[j] = v;
    }
}

void pr_init(PrState* s, const PrGraph* g) {
    memset(s, 0, sizeof *s);
    s->g = g;
}

int pr_add(PrState* s, uint16_t id, uint32_t bytes, uint8_t cls, uint16_t owner) {
    PrRes* r;
    if (s->n_res >= PR_MAX_RES || cls > PR_HOT) return PR_ERR_TABLE;
    r = &s->res[s->n_res++];
    r->id = id;
    r->bytes = bytes;
    r->cls = cls;
    r->owner = owner;
    r->lru = 0;
    r->loaded = 0;
    return PR_OK;
}

int pr_remove(PrState* s, uint16_t id) {
    uint16_t i;
    for (i = 0; i < s->n_res; i++) {
        if (s->res[i].id == id) {
            memmove(&s->res[i], &s->res[i + 1], (size_t)(s->n_res - i - 1) * sizeof(PrRes));
            s->n_res--;
            return PR_OK;
        }
    }
    return PR_ERR_TABLE;
}

int pr_set_loaded(PrState* s, uint16_t id, uint8_t loaded) {
    uint16_t i;
    for (i = 0; i < s->n_res; i++) {
        if (s->res[i].id == id) {
            s->res[i].loaded = loaded ? 1u : 0u;
            return PR_OK;
        }
    }
    return PR_ERR_TABLE;
}

int pr_touch(PrState* s, uint16_t id) {
    uint16_t i;
    for (i = 0; i < s->n_res; i++) {
        if (s->res[i].id == id) {
            s->clock++;
            s->res[i].lru = s->clock;
            return PR_OK;
        }
    }
    return PR_ERR_TABLE;
}

int pr_map_index(const PrGraph* g, const char* name) {
    uint16_t i;
    for (i = 0; i < g->n; i++) {
        if (strcmp(g->name[i], name) == 0) return (int)i;
    }
    return -1;
}

uint32_t pr_budget_bytes(const PrBudget* b) {
    return b->heap_free > b->reserve_floor ? b->heap_free - b->reserve_floor : 0u;
}

const char* pr_err_text(int err) {
    switch (err) {
        case PR_OK: return "ok";
        case PR_ERR_PINNED: return "pinned set larger than the budget: plan stream list must stream";
        case PR_ERR_MANDATORY: return "current map and one-exit neighbours larger than the budget";
        case PR_ERR_HOT: return "hot set larger than the budget (hot items never stream)";
        case PR_ERR_TABLE: return "residency table error (bad map index, full table or unknown id)";
        default: return "unknown residency error";
    }
}

static void bfs(PrState* s, uint16_t map) {
    uint16_t i, head = 0, tail = 0, u, e, v;
    const PrGraph* g = s->g;
    for (i = 0; i < g->n; i++) s->dist[i] = PR_FAR;
    s->dist[map] = 0;
    s->q[tail++] = map;
    while (head < tail) {
        u = s->q[head++];
        for (e = g->first[u]; e < g->first[u + 1]; e++) {
            v = g->edge[e];
            if (s->dist[v] == PR_FAR && s->dist[u] < PR_FAR - 1) {
                s->dist[v] = (uint8_t)(s->dist[u] + 1u);
                s->q[tail++] = v;
            }
        }
    }
}

void pr_plan_for_map(PrState* s, uint16_t map, const PrBudget* b, PrPlan* p) {
    uint16_t i, n_ord, n_load = 0;
    uint32_t budget, total = 0, pinned = 0, hot = 0, mand, kept, rem;
    int stop;

    memset(p, 0, sizeof *p);
    p->err = PR_OK;
    budget = pr_budget_bytes(b);
    p->budget_bytes = budget;
    if (s->g == 0 || map >= s->g->n) {
        p->err = PR_ERR_TABLE;
        return;
    }
    s->cur = map;
    bfs(s, map);
    p->any_map = (uint8_t)((s->g->flags[map] & 3u) != 0u);

    for (i = 0; i < s->n_res; i++) {
        total += s->res[i].bytes;
        if (s->res[i].cls == PR_PINNED) pinned += s->res[i].bytes;
        if (s->res[i].cls == PR_HOT) hot += s->res[i].bytes;
    }

    /* everything fits (N3DS): load what is missing, evict nothing */
    if (total <= budget) {
        for (i = 0; i < s->n_res; i++) {
            if (!s->res[i].loaded) p->load[p->n_load++] = s->res[i].id;
        }
        p->kept_bytes = total;
        return;
    }

    if (hot > budget) {
        /* hot items never stream and never leave: the plan cannot hold them */
        p->need_bytes = hot - budget;
        p->err = PR_ERR_HOT;
        return;
    }
    if (pinned + hot > budget) {
        /* stream list: largest pinned items first until pinned + hot fits (hot alone fits, so this always ends) */
        n_ord = 0;
        for (i = 0; i < s->n_res; i++) {
            if (s->res[i].cls == PR_PINNED) s->ord[n_ord++] = i;
        }
        sort_ord(s, n_ord, stream_before);
        rem = pinned + hot;
        for (i = 0; i < n_ord && rem > budget; i++) {
            p->stream[p->n_stream++] = s->res[s->ord[i]].id;
            rem -= s->res[s->ord[i]].bytes;
        }
        p->need_bytes = pinned + hot - budget;
        p->err = PR_ERR_PINNED;
        return;
    }

    /* mandatory: pinned and PR_MAP at distance 0 and 1 */
    mand = 0;
    for (i = 0; i < s->n_res; i++) {
        uint32_t d = dist_of(s, &s->res[i]);
        s->keep[i] = (uint8_t)(s->res[i].cls == PR_PINNED || s->res[i].cls == PR_HOT || (s->res[i].cls == PR_MAP && d <= 1u));
        if (s->keep[i]) mand += s->res[i].bytes;
    }
    if (mand > budget) {
        p->need_bytes = mand - budget;
        p->err = PR_ERR_MANDATORY;
        return;
    }
    kept = mand;

    /* optional: PR_NEIGHBOUR at distance 0 and 1, nearest and newest first; stop at the first that does not fit */
    n_ord = 0;
    for (i = 0; i < s->n_res; i++) {
        if (s->res[i].cls == PR_NEIGHBOUR && dist_of(s, &s->res[i]) <= 1u) s->ord[n_ord++] = i;
    }
    sort_ord(s, n_ord, rank_before);
    stop = 0;
    for (i = 0; i < n_ord; i++) {
        uint16_t k = s->ord[i];
        if (!stop && kept + s->res[k].bytes <= budget) {
            s->keep[k] = 1;
            kept += s->res[k].bytes;
        } else {
            stop = 1;
        }
    }

    /* the rest that is loaded: ranked by distance then LRU; the prefix that fits stays, the tail is evicted */
    n_ord = 0;
    for (i = 0; i < s->n_res; i++) {
        if (!s->keep[i] && s->res[i].loaded) s->ord[n_ord++] = i;
    }
    sort_ord(s, n_ord, rank_before);
    stop = 0;
    for (i = 0; i < n_ord; i++) {
        uint16_t k = s->ord[i];
        if (!stop && kept + s->res[k].bytes <= budget) {
            s->keep[k] = 1;
            kept += s->res[k].bytes;
        } else {
            stop = 1;
        }
    }
    /* evict: farthest first, then oldest first (reverse of the keep rank) */
    for (i = n_ord; i > 0; i--) {
        uint16_t k = s->ord[i - 1];
        if (!s->keep[k]) p->evict[p->n_evict++] = s->res[k].id;
    }

    for (i = 0; i < s->n_res; i++) {
        if (s->keep[i] && !s->res[i].loaded) {
            p->load[n_load++] = s->res[i].id;
        }
    }
    p->n_load = n_load;
    p->kept_bytes = kept;
}

/* STREAM1: boot plan (see pm_resident.h). Required items first; their sum must fit the budget. Then the optional items in the
 * order given: one is kept when it fits the budget left, else it streams and the next one is tried. */
int pr_boot_plan(const PrBootItem* it, unsigned n, uint32_t budget_bytes, PrBootPlan* p) {
    uint32_t req = 0, hot = 0, left;
    unsigned i;
    if (n > PR_BOOT_MAX || !it || !p) return PR_ERR_TABLE;
    for (i = 0; i < PR_BOOT_MAX; i++) p->keep[i] = 0;
    p->budget_bytes = budget_bytes;
    p->kept_bytes = 0;
    p->need_bytes = 0;
    p->err = PR_OK;
    for (i = 0; i < n; i++) {
        if (it[i].cls == PR_HOT) hot += it[i].bytes;
        if (it[i].cls == PR_PINNED || it[i].cls == PR_HOT) req += it[i].bytes;
    }
    if (hot > budget_bytes) { p->err = PR_ERR_HOT; p->need_bytes = hot - budget_bytes; return p->err; }
    if (req > budget_bytes) { p->err = PR_ERR_PINNED; p->need_bytes = req - budget_bytes; return p->err; }
    left = budget_bytes - req;
    for (i = 0; i < n; i++) {
        if (it[i].cls == PR_PINNED || it[i].cls == PR_HOT) {
            p->keep[i] = 1;
            p->kept_bytes += it[i].bytes;
        }
    }
    for (i = 0; i < n; i++) {
        if (it[i].cls != PR_CACHE) continue;
        if (it[i].bytes <= left) {
            p->keep[i] = 1;
            p->kept_bytes += it[i].bytes;
            left -= it[i].bytes;
        }
    }
    return p->err;
}

/* STREAM1: piece size rule (see pm_resident.h). Doubles while the doubled piece still reads in PR_PIECE_MS at rate_bps. */
uint32_t pr_piece_bytes(uint32_t rate_bps) {
    uint32_t piece = PR_PIECE_MIN;
    while (piece < PR_PIECE_MAX && (((uint64_t)piece << 1) * 50u) <= (uint64_t)rate_bps) piece <<= 1;
    return piece;
}
