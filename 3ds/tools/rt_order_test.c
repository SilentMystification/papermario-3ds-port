/* FLICKER5: draw order of the render task list (3ds/src/rt_order.c, the sort of src/model.c execute_render_tasks).
 * Recorded task list: two NO_ZB walls with equal dist and tie keys, plus three other tasks. The queue order is shuffled 200 times.
 * The draw order must be the same for every queue order (a NO_ZB wall has no depth test, so the order is the overlap).
 * `old` = the three swap passes this change replaces (dist only, queue order decides ties): it must show more than one order.
 * Prints `rt_order old_var <n>` and `rt_order new_var <n>`. Exit 1 when the new order varies. `--seed`: the old sort is the
 * tested sort, so the test must fail (exit 1 is expected by the script). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt_order.h"

#define NT 5
#define NSHUF 200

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

/* A task identity in the draw order: the k3 (arg) pointer key. */
static unsigned seq_of(const int* sorted, const RtKey* keys, int n, unsigned* out) {
    for (int i = 0; i < n; i++) out[i] = keys[sorted[i]].k3;
    return 0;
}

static int run(int seed_mode, int use_old, unsigned* vary) {
    /* recorded tasks: a, b are NO_ZB walls, equal dist 1200, texture key 0x10, different args. c, d, e other tasks. */
    const RtKey base[NT] = {
        { 1200, 0x10u, 0x1234u, 0xA000u }, /* wall a */
        { 1200, 0x10u, 0x1234u, 0xB000u }, /* wall b */
        {  500, 0x20u, 0x1234u, 0xC000u },
        { 4000000, 0x20u, 0x1234u, 0xD000u },
        { 900000, 0x30u, 0x1234u, 0xE000u },
    };
    unsigned first[NT], cur[NT];
    int distinct = 0;
    int shuf[NT], sorted[NT];
    RtKey keys[NT];
    srand(12345);
    for (int s = 0; s < NSHUF; s++) {
        for (int i = 0; i < NT; i++) shuf[i] = i;
        for (int i = NT - 1; i > 0; i--) { int r = rand() % (i + 1); int t = shuf[i]; shuf[i] = shuf[r]; shuf[r] = t; }
        for (int i = 0; i < NT; i++) keys[i] = base[shuf[i]]; /* queue position i holds task shuf[i] */
        if (use_old || seed_mode) old_sort(sorted, NT, keys);
        else { for (int i = 0; i < NT; i++) sorted[i] = i; rt_order_sort(sorted, NT, keys); }
        seq_of(sorted, keys, NT, cur);
        if (s == 0) memcpy(first, cur, sizeof cur);
        else if (memcmp(first, cur, sizeof cur) != 0) distinct++;
    }
    *vary = (unsigned)distinct;
    return distinct;
}

int main(int argc, char** argv) {
    int seed = argc > 1 && strcmp(argv[1], "--seed") == 0;
    unsigned old_v = 0, new_v = 0;
    run(0, 1, &old_v);
    printf("rt_order old_var %u\n", old_v);
    if (old_v == 0) { printf("FAIL rt_order: the old sort showed one order only (the recorded case does not reach the tie)\n"); return 1; }
    run(seed, 0, &new_v);
    printf("rt_order new_var %u\n", new_v);
    if (new_v != 0) { printf("FAIL rt_order: the draw order varies with the queue order (%u of %d)\n", new_v, NSHUF - 1); return 1; }
    printf("rt_order ok\n");
    return 0;
}
