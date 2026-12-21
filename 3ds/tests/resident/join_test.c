/* join_test.c: BUDGET4. Every map id of the game (gAreas[area].maps[map].id, generated table pm_map_join_tab.c) names
 * exactly one node of the residency graph (pm_map_graph_tab.c). Prints "join ok" or the failing ids.
 */
#include <stdio.h>
#include <string.h>

#include "pm_resident.h"

extern const PrGraph pr_graph;
extern const char* const pr_join_area[];
extern const uint16_t pr_join_first[];
extern const uint16_t pr_join_n_areas;
extern const uint16_t pr_join_n;
extern const char* const pr_join_name[];

int main(void) {
    int fails = 0, i, j;
    unsigned seen_graph[PR_MAX_MAPS];
    memset(seen_graph, 0, sizeof seen_graph);
    if (pr_join_n != 360) { printf("join FAIL: %u ids, want 360\n", (unsigned)pr_join_n); fails++; }
    if (pr_join_first[pr_join_n_areas] != pr_join_n) { printf("join FAIL: area table does not end at %u\n", (unsigned)pr_join_n); fails++; }
    for (i = 0; i < pr_join_n; i++) {
        int g = pr_map_index(&pr_graph, pr_join_name[i]);
        if (g < 0) { printf("join FAIL: id %s is not a graph node\n", pr_join_name[i]); fails++; continue; }
        /* two entries with one name are one node: world.c has kkj_26 twice (the second is unreachable, see its @bug) */
        if (seen_graph[g]++) printf("join note: id %s is named by two entries (one node)\n", pr_join_name[i]);
    }
    /* each area's ids are in that area's block: the area prefix matches the id's first word, when the id has one */
    for (i = 0; i < pr_join_n_areas; i++) {
        const char* a = pr_join_area[i] + 5; /* after "area_" */
        size_t al = strlen(a);
        for (j = pr_join_first[i]; j < pr_join_first[i + 1]; j++) {
            if (strncmp(pr_join_name[j], a, al) != 0) { printf("join note: %s in %s block (not the area prefix)\n", pr_join_name[j], pr_join_area[i]); }
        }
    }
    if (fails) { printf("join FAIL: %d problems\n", fails); return 1; }
    printf("join ok: %u ids, each one graph node of %u\n", (unsigned)pr_join_n, (unsigned)pr_graph.n);
    return 0;
}
