/* KPAB: the bounds of the flame pass (3ds/src/pm_flame.c) from the mesh that nd_flame_mesh builds. Every value below is read from the
 * arrays the pass gives the GPU: the index buffer, the vertex array (draw base vmain for the 63 rows of the main draw, and
 * vrow0 - 4 * NDFL_ROW0 for the row 0 draw), and the attribute 0 buffer (stride 1: mask_lin, stride 4: mask_x4). Run by host.d/flamebounds.sh. */
#include <stdio.h>
#include <stdint.h>
#include "nd_flame.h"

/* the step pass is not built here: nd_flame.c calls it (the host stub only counts) */
void pm_flame_gpu_step(unsigned phase) { (void)phase; }

static NdFlameVtx vm[NDFL_VMAIN + NDFL_VROW0];
static uint16_t ix[NDFL_IMAIN + NDFL_IROW0];
static uint8_t shape[NDFL_PIX / 2];

int main(void) {
    unsigned fails = 0, i;
    for (i = 0; i < sizeof shape; i++) shape[i] = (uint8_t)(i * 37u + 11u);
    NdFlameVtx* vmain = vm;
    NdFlameVtx* vrow0 = vm + NDFL_VMAIN; /* pm_flame.c build(): vrow0 = vmain + NDFL_VMAIN */
    nd_flame_mesh(shape, vmain, vrow0, ix);

    const unsigned base_row0 = NDFL_VMAIN - 4u * NDFL_ROW0; /* pm_flame.c step_draw: mesh_bind(vrow0 - 4 * NDFL_ROW0), counted from vmain */
    unsigned max_main = 0, min_row0 = ~0u, max_row0 = 0, max_all = 0;
    for (i = 0; i < NDFL_IMAIN; i++) if (ix[i] > max_main) max_main = ix[i];
    for (i = NDFL_IMAIN; i < NDFL_IMAIN + NDFL_IROW0; i++) {
        if (ix[i] > max_row0) max_row0 = ix[i];
        if (ix[i] < min_row0) min_row0 = ix[i];
    }
    for (i = 0; i < NDFL_IMAIN + NDFL_IROW0; i++) if (ix[i] > max_all) max_all = ix[i];

    const unsigned vtx_n = NDFL_VMAIN + NDFL_VROW0;               /* vertices allocated in pm_flame.c build() */
    const unsigned attr0_n = NDFL_PIX * 4;                         /* mask_lin bytes (one per vertex index) */
    const unsigned attr0_x4 = NDFL_PIX * 16;                       /* mask_x4 bytes (stride 4) */
    const unsigned pad = 256;                                      /* PAD_BYTES in pm_flame.c */
    const unsigned row0_lo = base_row0 + min_row0, row0_hi = base_row0 + max_row0;

    printf("FACT main draw: index max %u (limit %u), vertex base 0\n", max_main, NDFL_VMAIN);
    printf("FACT row0 draw: index min %u max %u, vertex base %u, vertex address min %u max %u (region %u..%u of %u)\n",
        min_row0, max_row0, base_row0, row0_lo, row0_hi, NDFL_VMAIN, vtx_n - 1, vtx_n);
    printf("FACT attr0 index max %u: stride 1 reads byte %u of %u (+pad %u), stride 4 reads byte %u of %u (+pad %u)\n",
        max_all, max_all, attr0_n, pad, 4u * max_all, attr0_x4, pad);

    if (max_main > 4u * (NDFL_PIX - 1u) + 2u || max_main >= NDFL_VMAIN) { printf("flame bounds: main index out of range\n"); fails++; }
    if (min_row0 < 4u * NDFL_ROW0 || max_row0 >= NDFL_VMAIN) { printf("flame bounds: row0 index out of range\n"); fails++; }
    if (row0_lo < NDFL_VMAIN || row0_hi >= vtx_n) { printf("flame bounds: row0 vertex address out of the row0 region\n"); fails++; }
    if (max_all + 1u > attr0_n) { printf("flame bounds: attr0 stride 1 index out of range\n"); fails++; }
    if (4u * max_all + 1u > attr0_x4 + pad) { printf("flame bounds: attr0 stride 4 index out of range\n"); fails++; }
    if (NDFL_IMAIN + NDFL_IROW0 != 3 * NDFL_W * NDFL_H) { printf("flame bounds: index count\n"); fails++; } /* one triangle per output texel, 3 indices each */
    if (fails) { printf("flame bounds FAIL %u\n", fails); return 1; }
    printf("flame bounds ok\n");
    return 0;
}
