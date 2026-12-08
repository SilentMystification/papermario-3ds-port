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

    EQ((isk & G_LIGHTING) != 0, 1);
    EQ(nd_rng_geom_ok(isk, 0, 0, 1, 1), 1);
    EQ(nd_rng_geom_ok(isk, cull, 1, 1, 1), 1);
    EQ(nd_rng_geom_ok(isk, 0, 0, 0, 1), 0);     /* no GPU lighting */
    EQ(nd_rng_geom_ok(isk, unlit, 1, 1, 1), 0); /* lighting changes inside the group */
    EQ(nd_rng_geom_ok(G_ZBUFFER, 0, 0, 0, 1), 1);
    EQ(nd_rng_geom_ok(G_FOG, 0, 0, 1, 0), 0);
    if (!bad) printf("rnggeom ok\n");
    return bad != 0;
}
