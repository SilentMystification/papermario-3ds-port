/* FLICKER5: draw order of the render task list (rt_order.h). */
#include "rt_order.h"

/* Group of a dist: 0 at most 800000 (descending), 1 below 3000000 (ascending), 2 from 3000000 on (descending). */
static int rt_group(int32_t d) { return d <= 800000 ? 0 : (d < 3000000 ? 1 : 2); }

int rt_order_before(const RtKey* a, const RtKey* b, int ia, int ib) {
    const int ga = rt_group(a->dist), gb = rt_group(b->dist);
    if (ga != gb) return ga < gb;
    if (a->dist != b->dist) return ga == 1 ? a->dist < b->dist : a->dist > b->dist;
    if (a->k1 != b->k1) return a->k1 < b->k1;
    if (a->k2 != b->k2) return a->k2 < b->k2;
    if (a->k3 != b->k3) return a->k3 < b->k3;
    return ia < ib;
}

void rt_order_sort(int* idx, int n, RtKeyFn key, const void* ctx) {
    for (int i = 1; i < n; i++) {
        const int v = idx[i];
        RtKey kv;
        key(ctx, v, &kv);
        int j = i;
        while (j > 0) {
            RtKey kp;
            key(ctx, idx[j - 1], &kp);
            if (!rt_order_before(&kv, &kp, v, idx[j - 1])) break;
            idx[j] = idx[j - 1];
            j--;
        }
        idx[j] = v;
    }
}
