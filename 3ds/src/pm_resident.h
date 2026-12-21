/* pm_resident.h: residency planner (BUDGET1 step 1). Pure C: no game headers, no malloc, no division in the policy.
 * The caller owns every array (PrState holds them). Not wired into the game yet.
 *
 * Classes:
 *   PR_PINNED     always wanted, never evicted (audio, UI, party, common logic).
 *   PR_MAP        owned by a map; wanted while the owner is the current map or one exit away (must-have).
 *   PR_NEIGHBOUR  owned by a map; wanted while the owner is one exit away or the current map (optional, dropped when it does not fit).
 *   PR_CACHE      loaded only with spare budget; evicted before any wanted item.
 *   PR_HOT        read every frame or every map walk (BUDGET2): never evicted, kept with the pinned set.
 *                 A hot item never streams: when the hot set alone is larger than the budget, PR_ERR_HOT.
 *
 * Hot items (PR_HOT) are kept like pinned items and never evicted. Pinned + hot must fit, else the pinned items
 * stream (PR_ERR_PINNED); hot alone must fit, else PR_ERR_HOT.
 * Budget: pr_budget_bytes = heap_free - reserve_floor (0 when reserve_floor >= heap_free).
 * If the total of all resources fits the budget, the plan loads what is missing and evicts nothing (N3DS).
 * Otherwise the policy keeps, in this order: pinned (must fit, else PR_ERR_PINNED with the stream list),
 * PR_MAP at distance 0 and 1 (must fit, else PR_ERR_MANDATORY), PR_NEIGHBOUR at distance 0 and 1 (prefix that fits),
 * then the loaded items not kept, ranked by graph distance then least recently used (nearest and newest kept first).
 * The first item that does not fit ends the keep prefix, so every evicted item ranks behind every kept one.
 * Eviction order = reverse of the keep rank: farthest first, then oldest first.
 */
#ifndef PM_RESIDENT_H
#define PM_RESIDENT_H

#include <stdint.h>

#define PR_MAX_RES   512u
#define PR_MAX_MAPS  512u
#define PR_NO_OWNER  0xFFFFu
#define PR_FAR       255u

#define PR_PINNED    0u
#define PR_MAP       1u
#define PR_NEIGHBOUR 2u
#define PR_CACHE     3u
#define PR_HOT       4u

#define PR_OK            0
#define PR_ERR_PINNED    1   /* pinned set > budget: plan.stream lists the items that must stream */
#define PR_ERR_MANDATORY 2   /* pinned + current/neighbour map set > budget: plan.need_bytes is the shortfall */
#define PR_ERR_TABLE     3   /* bad map index, table full, or unknown id */
#define PR_ERR_HOT       4   /* hot set larger than the budget: hot items never stream, need_bytes is the shortfall */

/* Map graph (generated: 3ds/tools/gen_map_graph.py). Undirected CSR: edges of map i are edge[first[i]] .. edge[first[i+1]-1].
 * flags bit0: a dynamic exit (any map) is not in the table; bit1: sprintf exit names. */
typedef struct {
    uint16_t             n;
    const char* const*   name;
    const uint32_t*      bytes;
    const uint8_t*       flags;
    const uint16_t*      first;
    const uint16_t*      edge;
} PrGraph;

typedef struct {
    uint32_t heap_free;      /* bytes free on the heap at run time */
    uint32_t reserve_floor;  /* bytes never planned (leave, soc, the rest of the game heap) */
} PrBudget;

typedef struct {
    uint16_t id;
    uint32_t bytes;
    uint8_t  cls;
    uint16_t owner;   /* map index, or PR_NO_OWNER */
    uint32_t lru;     /* clock value of the last touch */
    uint8_t  loaded;  /* 1 while resident (set by the caller from the plan) */
} PrRes;

typedef struct {
    const PrGraph* g;
    PrRes    res[PR_MAX_RES];
    uint16_t n_res;
    uint16_t cur;          /* current map index (set by pr_plan_for_map) */
    uint32_t clock;
    uint8_t  dist[PR_MAX_MAPS];
    uint16_t q[PR_MAX_MAPS];
    uint16_t ord[PR_MAX_RES];
    uint8_t  keep[PR_MAX_RES];
} PrState;

typedef struct {
    uint16_t load[PR_MAX_RES];     /* wanted and not loaded: load, in order */
    uint16_t n_load;
    uint16_t evict[PR_MAX_RES];    /* loaded and not kept: evict, farthest and oldest first */
    uint16_t n_evict;
    uint16_t stream[PR_MAX_RES];   /* PR_ERR_PINNED: pinned items that must stream (largest first) */
    uint16_t n_stream;
    uint32_t budget_bytes;
    uint32_t kept_bytes;
    uint32_t need_bytes;           /* error: bytes short */
    uint8_t  any_map;              /* 1: the current map has exits the table does not know (flags) */
    int      err;                  /* PR_OK or PR_ERR_* */
} PrPlan;

void        pr_init(PrState* s, const PrGraph* g);
int         pr_add(PrState* s, uint16_t id, uint32_t bytes, uint8_t cls, uint16_t owner);
int         pr_remove(PrState* s, uint16_t id);
int         pr_set_loaded(PrState* s, uint16_t id, uint8_t loaded);
int         pr_touch(PrState* s, uint16_t id);
int         pr_map_index(const PrGraph* g, const char* name);  /* -1 when unknown */
uint32_t    pr_budget_bytes(const PrBudget* b);
void        pr_plan_for_map(PrState* s, uint16_t map, const PrBudget* b, PrPlan* p);
const char* pr_err_text(int err);

/* STREAM1: boot plan of the ROM and the audio, one budget (heap free minus the reserve floor). Required items (PR_PINNED, PR_HOT)
 * always stay resident; they fail the plan when they do not fit (PR_ERR_HOT when the hot items alone do not fit, else
 * PR_ERR_PINNED). Optional items (PR_CACHE) are taken in the order given, each one only when it fits the budget left by the
 * items before it; an item that does not fit streams (not resident) and the next one is still tried. No division. */
#define PR_BOOT_MAX 8u

typedef struct {
    const char* name;
    uint32_t    bytes;
    uint8_t     cls;      /* PR_PINNED, PR_HOT (required) or PR_CACHE (optional) */
} PrBootItem;

typedef struct {
    uint8_t  keep[PR_BOOT_MAX];  /* 1: resident, 0: streams (optional items only; required items are always 1 on PR_OK) */
    uint32_t budget_bytes;
    uint32_t kept_bytes;
    uint32_t need_bytes;         /* error: bytes short of the required set */
    int      err;                /* PR_OK, PR_ERR_HOT or PR_ERR_PINNED */
} PrBootPlan;

int pr_boot_plan(const PrBootItem* it, unsigned n, uint32_t budget_bytes, PrBootPlan* p);

/* STREAM1: bytes of one ROM piece read from SD. The largest power of two in [PR_PIECE_MIN, PR_PIECE_MAX] whose read takes at most 20 ms
  at rate_bps bytes per second (piece / rate <= 20 ms, tested as piece * 50 <= rate). rate_bps 0 (rate
 * not measured yet) gives PR_PIECE_MIN. Shifts only: the piece doubles, no division. */
#define PR_PIECE_MIN 0x8000u   /* 32 KB */
#define PR_PIECE_MAX 0x40000u  /* 256 KB */
uint32_t pr_piece_bytes(uint32_t rate_bps);

#endif
