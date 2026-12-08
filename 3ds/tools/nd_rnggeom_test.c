/* BEHAVFIX host test: which groups of a shape list are native draws (include/nd_rnggeom.h). The model records have no other
 * draw path, so a lit group that is refused is a model that is never drawn (the black frames of Dry Dry Ruins, isk_02). */
#include <stdio.h>
#include "ultra64.h"
#include "nd_rnggeom.h"

static int bad;
#define EQ(a, b) do { if ((a) != (b)) { bad++; printf("rnggeom FAIL line %d\n", __LINE__); } } while (0)

int main(void) {
    const uint32_t isk = 0x00220400; /* the geometry word of the isk_02 frame models: lighting, back cull, smooth */
    const uint32_t cull[1][2] = { { ~(uint32_t)G_CULL_BACK, 0 } };
    const uint32_t unlit[1][2] = { { ~(uint32_t)G_LIGHTING, 0 } };
    const uint16_t mid[1] = { 2 }, end[1] = { 6 }; /* triangles of a 6 triangle group in front of the change */

    EQ((isk & G_LIGHTING) != 0, 1);
    EQ(nd_rng_geom_ok(isk, 0, 0, 0, 6, 1, 1), 1);
    EQ(nd_rng_geom_ok(isk, cull, mid, 1, 6, 1, 1), 1);
    EQ(nd_rng_geom_ok(isk, 0, 0, 0, 6, 0, 1), 0);        /* no GPU lighting */
    EQ(nd_rng_geom_ok(isk, unlit, mid, 1, 6, 1, 1), 0);  /* lighting changes between the triangles of the group */
    EQ(nd_rng_geom_ok(isk, unlit, end, 1, 6, 1, 1), 1);  /* RUINS2: behind the last triangle (isk_02 o1975) */
    EQ(nd_rng_geom_ok(G_ZBUFFER, 0, 0, 0, 6, 0, 1), 1);
    EQ(nd_rng_geom_ok(G_FOG, 0, 0, 0, 6, 1, 0), 0);
    if (!bad) printf("rnggeom ok\n");
    return bad != 0;
}
