/* SBK1: host test of nd_texw0 for a T mask period longer than the loaded rows (super block beam: 64 rows loaded at TMEM 0, the same image loaded at
 * TMEM 0x100, mask 128, SetTileSize of 64 x 512 texels). The window must be the 64 loaded rows (the GPU repeat makes the period); with no second load
 * at the next TMEM address the window stays the tile size. Prints "sbk1 texw ok" or "sbk1 texw FAIL <case>". */
#include <stdio.h>
#include <string.h>
#include "ultra64.h"
#include "nd.h"
#include "nd_int.h"

unsigned short* nuGfxZBuffer; /* nd_texwin.c reads its address only */

static void base(NdTst* t, NdTexM* m, const void* img) {
    memset(t, 0, sizeof *t); memset(m, 0, sizeof *m);
    t->timg_stride = 64; t->tile_fmt[0] = 4; t->tile_siz[0] = 0; /* I, 4 bit */
    t->tile_wrap[0][0] = 0; t->tile_wrap[0][1] = 0; t->tile_wrap[0][2] = 6; t->tile_wrap[0][3] = 7;
    t->tile_tmem[0] = 0;
    t->ldrec[0].tmem = 0; t->ldrec[0].img = img; t->ldrec[0].stride = 64;
    m->ld_valid = 1; m->ld_x = 0; m->ld_y = 0; m->ld_w = 32; m->ld_h = 64;
}

int main(void) {
    static unsigned char img[64 * 64 / 2];
    NdTst t; NdTexM m; NdWin o;
    base(&t, &m, img);
    nd_texw0(&t, &m, img, 0, 0, 63 << 2, 511 << 2, &o);
    if (o.h != 512 || o.w != 64) { printf("sbk1 texw FAIL no second load h %d w %d\n", o.h, o.w); return 1; }
    t.ldrec[1].tmem = 0x100; t.ldrec[1].img = img; t.ldrec[1].stride = 64;
    nd_texw0(&t, &m, img, 0, 0, 63 << 2, 511 << 2, &o);
    if (o.h != 64 || o.w != 64) { printf("sbk1 texw FAIL second load at 0x100 h %d w %d\n", o.h, o.w); return 1; }
    t.ldrec[1].tmem = 0x180; /* not the next rows */
    nd_texw0(&t, &m, img, 0, 0, 63 << 2, 511 << 2, &o);
    if (o.h != 512) { printf("sbk1 texw FAIL second load elsewhere h %d\n", o.h); return 1; }
    t.ldrec[1].tmem = 0x100; t.tile_wrap[0][3] = 8; /* period 256 is more than twice the loaded rows */
    nd_texw0(&t, &m, img, 0, 0, 63 << 2, 511 << 2, &o);
    if (o.h != 512) { printf("sbk1 texw FAIL period 256 h %d\n", o.h); return 1; }
    printf("sbk1 texw ok\n");
    return 0;
}
