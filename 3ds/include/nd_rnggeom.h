/* BEHAVFIX: may a group of a shape list be drawn natively from the static pools? gg is the geometry mode at the group start,
 * ops the geometry changes inside it ({and, or} pairs), at the number of group triangles in front of each change (nd_dlc gat),
 * ntri the group's triangle count. A change behind the last triangle acts on no triangle of the group and is not tested
 * (RUINS2: isk_02 o1975 turns lighting off there, in front of its second vertex load). A lit group is a native draw when the GPU can light it (pm5): the
 * model records have no other draw path, so a refusal means that the model is not drawn at all. The lighting and texgen bits
 * must hold for the whole group (the RSP lights at the vertex load). */
#ifndef ND_RNGGEOM_H
#define ND_RNGGEOM_H
#include <stdint.h>
static inline int nd_rng_geom_ok(uint32_t gg, const uint32_t (*ops)[2], const uint16_t* at, unsigned nops, unsigned ntri, int lit_ok, int fog_ok) {
    const uint32_t lm = G_LIGHTING | G_TEXTURE_GEN;
    const uint32_t bad = (lit_ok ? 0u : (uint32_t)G_LIGHTING) | (fog_ok ? 0u : (uint32_t)G_FOG);
    uint32_t x = gg;
    unsigned q;
    if (x & bad) return 0;
    for (q = 0; q < nops && at[q] < ntri; q++) {
        x = (x & ops[q][0]) | ops[q][1];
        if ((x & bad) || (x & lm) != (gg & lm)) return 0;
    }
    return 1;
}
#endif
