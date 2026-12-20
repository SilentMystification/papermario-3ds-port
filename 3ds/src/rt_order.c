/* FLICKER5: draw order of the render task list (rt_order.h). */
#include "rt_order.h"

/* Group of a dist: 0 at most 800000 (descending), 1 below 3000000 (ascending), 2 from 3000000 on (descending). */
static int rt_group(int32_t d) { return d <= 800000 ? 0 : (d < 3000000 ? 1 : 2); }

int rt_order_before(const RtKey* keys, int a, int b) {
    const RtKey* ka = &keys[a];
    const RtKey* kb = &keys[b];
    const int ga = rt_group(ka->dist), gb = rt_group(kb->dist);
    if (ga != gb) return ga < gb;
    if (ka->dist != kb->dist) return ga == 1 ? ka->dist < kb->dist : ka->dist > kb->dist;
    if (ka->k1 != kb->k1) return ka->k1 < kb->k1;
    if (ka->k2 != kb->k2) return ka->k2 < kb->k2;
    if (ka->k3 != kb->k3) return ka->k3 < kb->k3;
    return a < b;
}

void rt_order_sort(int* idx, int n, const RtKey* keys) {
    for (int i = 1; i < n; i++) {
        const int v = idx[i];
        int j = i;
        while (j > 0 && rt_order_before(keys, v, idx[j - 1])) {
            idx[j] = idx[j - 1];
            j--;
        }
        idx[j] = v;
    }
}
