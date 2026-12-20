/* FLICKER5: draw order of the render task list (3ds/src/rt_order.c, the sort of src/model.c execute_render_tasks).
 * Case A (no ties): 500 generated lists with distinct dist. The old sort (the three swap passes this change replaces, copied here)
 * and the new sort must give the same draw order, byte-equal.
 * Case B (ties): recorded walls with equal dist and their generated variants. The new order must not depend on the queue order
 * (200 shuffles). The old sort is printed for information (it varies).
 * Seeded faults: `--seed1` flips the dist key of group 1 in the new run (case A must fail); `--seed2` runs the old sort as the new
 * one (case B must fail). The script runs both and expects exit 1. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt_order.h"

#define MAXN 40
#define NLISTS 500
#define NSHUF 200

typedef struct { RtKey k[MAXN]; int n; int flip; } List;

static void key_of(const void* ctx, int i, RtKey* out) {
    const List* L = (const List*)ctx;
    *out = L->k[i];
    if (L->flip && out->dist > 800000 && out->dist < 3000000) out->dist = 2900000 - out->dist; /* seeded fault 1: reverses group 1 */
}

/* The old three passes (dist only, unstable). */
static void old_sort(int* sorted, int n, const RtKey* keys) {
    int i, j;
    for (i = 0; i < n; i++) sorted[i] = i;
    for (i = 0; i < n - 1; i++)
        for (j = i + 1; j < n; j++)
            if (keys[sorted[i]].dist > keys[sorted[j]].dist) { int t = sorted[i]; sorted[i] = sorted[j]; sorted[j] = t; }
    for (i = 0; i < n - 1; i++) {
        if (keys[sorted[i]].dist >= 3000000) {
            for (j = i + 1; j < n; j++)
                if (keys[sorted[i]].dist < keys[sorted[j]].dist) { int t = sorted[i]; sorted[i] = sorted[j]; sorted[j] = t; }
        }
    }
    for (i = 0; i < n - 1; i++) {
        if (keys[sorted[i]].dist > 800000) break;
        for (j = i + 1; j < n; j++) {
            if (keys[sorted[j]].dist > 800000) break;
            if (keys[sorted[i]].dist < keys[sorted[j]].dist) { int t = sorted[i]; sorted[i] = sorted[j]; sorted[j] = t; }
        }
    }
}

static int rnd(int m) { return rand() % m; }

static int dist_of_group(void) {
    switch (rnd(3)) {
        case 0: return rnd(800001);
        case 1: return 800001 + rnd(2199999);
        default: return 3000000 + rnd(9000000);
    }
}

/* Case A: distinct dist, random keys. */
static int case_a(int seed_mode) {
    static List L;
    static int oldo[MAXN], newo[MAXN];
    int fails = 0;
    for (int s = 0; s < NLISTS; s++) {
        L.n = 2 + rnd(MAXN - 1);
        L.flip = seed_mode == 1;
        for (int i = 0; i < L.n; i++) {
            int d;
            int ok;
            do {
                d = dist_of_group();
                ok = 1;
                for (int j = 0; j < i; j++) if (L.k[j].dist == d) ok = 0;
            } while (!ok);
            L.k[i].dist = d;
            L.k[i].k1 = (unsigned)rnd(4) * 0x10u;
            L.k[i].k2 = 0x1234u;
            L.k[i].k3 = 0xA000u + (unsigned)i * 0x40u;
        }
        old_sort(oldo, L.n, L.k);
        for (int i = 0; i < L.n; i++) newo[i] = i;
        rt_order_sort(newo, L.n, key_of, &L);
        if (memcmp(oldo, newo, sizeof(int) * (size_t)L.n) != 0) fails++;
    }
    printf("rt_order A lists %d differ %d\n", NLISTS, fails);
    return fails;
}

/* Case B: equal dist ties. Returns the number of lists whose order changed with the queue order. */
static int case_b(int seed_mode) {
    static List L;
    static int base_o[MAXN], o[MAXN], perm[MAXN];
    int varied = 0, oldvar = 0;
    for (int s = 0; s < 20; s++) {
        /* two walls with equal dist and equal texture key, plus other tasks; the walls differ in arg pointer only */
        L.n = 4 + rnd(MAXN - 4);
        L.flip = 0;
        for (int i = 0; i < L.n; i++) {
            L.k[i].dist = i < 2 ? 1200 + s * 1000 : (int)(rnd(900000) + 1);
            if (i >= 2 && rnd(3) == 0) L.k[i].dist = 1200 + s * 1000; /* more ties */
            L.k[i].k1 = i < 2 ? 0x10u : (unsigned)rnd(4) * 0x10u;
            L.k[i].k2 = 0x1234u;
            L.k[i].k3 = 0xA000u + (unsigned)i * 0x40u;
        }
        /* queue order: the task of index i sits at queue position perm[i] */
        for (int sh = 0; sh < NSHUF; sh++) {
            for (int i = 0; i < L.n; i++) perm[i] = i;
            for (int i = L.n - 1; i > 0; i--) { int r = rnd(i + 1); int t = perm[i]; perm[i] = perm[r]; perm[r] = t; }
            RtKey q[MAXN];
            for (int i = 0; i < L.n; i++) q[i] = L.k[perm[i]];
            List Q; Q.n = L.n; Q.flip = 0; memcpy(Q.k, q, sizeof q);
            if (seed_mode == 2) old_sort(o, L.n, q); /* seeded fault 2: the old sort */
            else { for (int i = 0; i < L.n; i++) o[i] = i; rt_order_sort(o, L.n, key_of, &Q); }
            /* identify each drawn task by its k3 (the task identity): map queue position back to task index */
            int ident[MAXN];
            for (int i = 0; i < L.n; i++) ident[i] = perm[o[i]];
            if (sh == 0) memcpy(base_o, ident, sizeof(int) * (size_t)L.n);
            else if (memcmp(base_o, ident, sizeof(int) * (size_t)L.n) != 0) { varied++; break; }
            int oo[MAXN]; old_sort(oo, L.n, q); int oi[MAXN]; for (int i = 0; i < L.n; i++) oi[i] = perm[oo[i]];
            if (sh > 0 && memcmp(base_o, oi, sizeof(int) * (size_t)L.n) != 0) oldvar = 1;
        }
    }
    printf("rt_order B lists 20 varied %d (old sort queue-dependent: %d)\n", varied, oldvar);
    return varied;
}

int main(int argc, char** argv) {
    int seed1 = argc > 1 && strcmp(argv[1], "--seed1") == 0;
    int seed2 = argc > 1 && strcmp(argv[1], "--seed2") == 0;
    int fa, fb;
    srand(12345);
    fa = case_a(seed1 ? 1 : 0);
    srand(54321);
    fb = case_b(seed2 ? 2 : 0);
    if (fa != 0) { printf("FAIL rt_order A: new order differs from the old sort on distinct dist (%d lists)\n", fa); return 1; }
    if (fb != 0) { printf("FAIL rt_order B: the order depends on the queue order (%d lists)\n", fb); return 1; }
    printf("rt_order ok\n");
    return 0;
}
