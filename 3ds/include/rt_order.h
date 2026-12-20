/* FLICKER5: the draw order of the render task list (src/model.c execute_render_tasks). A total order: the dist key, then a fixed
 * task key (texture key, then the gfx function and arg pointers), then the queue index as the last tie. A walker draw with no
 * depth test (RENDER_MODE_SURFACE_OPA_NO_ZB) decides its overlap by this order only. */
#ifndef RT_ORDER_H
#define RT_ORDER_H
#include <stdint.h>

typedef struct RtKey {
    int32_t dist;  /* RenderTask.dist (the sort key of the task) */
    uint32_t k1;   /* texture key of a plain model task (bat1_key), 0 otherwise */
    uint32_t k2;   /* the task gfx function pointer */
    uint32_t k3;   /* the task arg pointer */
} RtKey;

/* Key function: fills the key of queue index i of ctx (the caller's task list). Keys are built per comparison: no key array. */
typedef void (*RtKeyFn)(const void* ctx, int i, RtKey* out);
/* Order of two tasks a (queue index ia) and b (ib): the passes of execute_render_tasks as one key. dist descending at most 800000,
 * dist ascending between 800000 and 3000000, dist descending from 3000000 on; then k1, k2, k3 ascending; then ia before ib.
 * Returns 1 when a comes before b. */
int rt_order_before(const RtKey* a, const RtKey* b, int ia, int ib);
/* Stable insertion sort of idx[0..n) (queue indices) by rt_order_before. Output is the same for every input order of the same tasks. */
void rt_order_sort(int* idx, int n, RtKeyFn key, const void* ctx);

#endif
