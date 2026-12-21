/* pm_mapcache.h: per-map cache store (BUDGET4). Heap copies of the decoded map hit data, one per map, planned by pm_resident.
 * The plan (pr_plan_for_map) decides what is held: the current map and its exits are must-have (PR_MAP), the rest is
 * held while the budget has room and evicted by graph distance then LRU. A held copy is never changed by the store:
 * mc_get returns the bytes that mc_put was given, so the caller reads the same bytes as a fresh decode.
 * Pure C apart from malloc/free. Not wired into the game yet (see the commit that adds the hook).
 */
#ifndef PM_MAPCACHE_H
#define PM_MAPCACHE_H

#include <stdint.h>
#include "pm_resident.h"

typedef struct {
    PrState     plan;                    /* one PrRes per map: id = owner = map index, cls PR_MAP, bytes = planning size */
    PrPlan      last;                    /* the last plan (load and evict lists) */
    uint8_t*    data[PR_MAX_MAPS];       /* heap copies, NULL when not held */
    uint32_t    size[PR_MAX_MAPS];       /* size of each copy */
    uint32_t    held_bytes;              /* sum of held copies (actual) */
    uint32_t    budget;                  /* actual limit for held_bytes (pr_budget_bytes at the last plan) */
    uint32_t    key[PR_MAX_MAPS];        /* ROM offset of the held copy's asset (0: none): a copy is used for its own asset only */
} McStore;

int         mc_init(McStore* s, const PrGraph* g, const uint32_t* plan_bytes); /* plan_bytes[i]: planning size of map i */
int         mc_plan(McStore* s, uint16_t map, uint32_t heap_free, uint32_t reserve_floor); /* runs the plan, frees the evict list */
int         mc_put(McStore* s, uint16_t map, const uint8_t* src, uint32_t n); /* copies src in; refused when over budget or not planned */
int         mc_put_keyed(McStore* s, uint16_t map, const uint8_t* src, uint32_t n, uint32_t key); /* mc_put with the asset key (ROM offset, not 0) */
/* BUDGET6: the hit decode rule (pm_map.c decode_yay0). mc_hit_fill: 1 when dst holds the copy of this asset (the caller skips its
 * decode and runs the same effects after it). mc_hit_keep: after a real decode of the asset, copies the decoded (pre-swap) bytes; 1 when kept. */
int         mc_hit_fill(const McStore* s, uint16_t map, uint32_t key, uint8_t* dst, uint32_t n);
int         mc_hit_keep(McStore* s, uint16_t map, uint32_t key, const uint8_t* decoded, uint32_t n);
int         mc_held(const McStore* s, uint16_t map);
/* BUDGET8: the source order of a map asset's bytes (pm_map.c decode_yay0). Order: the store (only when mch: a held hit), the prefetch take,
 * then the shape file (shp) or the Yay0 decode. Each try returns 1 when it filled dst; a shape try always returns 1 (its failure is logged there).
 * Returns the source that filled dst (MC_SRC_*); MC_SRC_FAIL when the decode failed (the caller stops). */
enum { MC_SRC_STORE = 1, MC_SRC_PREFETCH, MC_SRC_SHAPE, MC_SRC_DECODE, MC_SRC_FAIL };
typedef int (*McTry)(void* ctx);
int         mc_src_fill(int mch, int shp, McTry store, McTry prefetch, McTry shape, McTry decode, void* ctx);
const uint8_t* mc_get(const McStore* s, uint16_t map, uint32_t n);             /* the held copy when its size is n, else NULL */
void        mc_clear(McStore* s);

#endif
