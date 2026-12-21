/* game_tables_test.c: BUDGET6. The game image tables (3ds/src/pm_map_tab.c, pm_map_join_tab.c, generated, no names) equal the
 * host tables (names, bytes): first, edge and flags of every node, planning KB = bytes rounded up, and every id of the join
 * names the same node in both. Prints "game tables ok". The game tables are included here (same generated files, not copies).
 */
#include <stdio.h>
#include <string.h>

#include "../../src/pm_map_tab.c"
#include "../../src/pm_map_join_tab.c"

extern const PrGraph pr_graph;
extern const char* const pr_join_name[];
extern const uint16_t pr_join_first[];
extern const uint16_t pr_join_n_areas;
extern const uint16_t pr_join_n;

int main(void) {
    int fails = 0;
    uint32_t m, e;
    if (pm_map_graph.n != pr_graph.n) { printf("game tables FAIL: node count %u vs %u\n", (unsigned)pm_map_graph.n, (unsigned)pr_graph.n); fails++; }
    for (m = 0; m <= pr_graph.n; m++) if (pm_map_graph.first[m] != pr_graph.first[m]) { printf("game tables FAIL: first[%u]\n", (unsigned)m); fails++; break; }
    for (e = 0; e < pr_graph.first[pr_graph.n]; e++) if (pm_map_graph.edge[e] != pr_graph.edge[e]) { printf("game tables FAIL: edge[%u]\n", (unsigned)e); fails++; break; }
    for (m = 0; m < pr_graph.n; m++) {
        if (pm_map_graph.flags[m] != pr_graph.flags[m]) { printf("game tables FAIL: flags of node %u\n", (unsigned)m); fails++; break; }
    }
    for (m = 0; m < pr_graph.n; m++) {
        if (pm_map_kb[m] != (pr_graph.bytes[m] + 1023u) / 1024u) { printf("game tables FAIL: kb of node %u\n", (unsigned)m); fails++; break; }
    }
    if (pm_join_areas != pr_join_n_areas) { printf("game tables FAIL: area count\n"); fails++; }
    for (m = 0; m <= pr_join_n_areas; m++) if (pm_join_area_first[m] != pr_join_first[m]) { printf("game tables FAIL: area first %u\n", (unsigned)m); fails++; break; }
    for (m = 0; m < pr_join_n; m++) {
        int g = pr_map_index(&pr_graph, pr_join_name[m]);
        if (g < 0 || pm_join_node[m] != (uint16_t)g) { printf("game tables FAIL: id %s node %u\n", pr_join_name[m], (unsigned)pm_join_node[m]); fails++; break; }
    }
    if (fails) { printf("game tables FAIL: %d problems\n", fails); return 1; }
    printf("game tables ok: %u nodes, %u edges, %u ids\n", (unsigned)pr_graph.n, (unsigned)pr_graph.first[pr_graph.n], (unsigned)pr_join_n);
    return 0;
}
