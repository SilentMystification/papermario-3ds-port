#!/bin/sh
# HOSTTIER: fast
# SEED6: draw_image_with_clipping (src/draw_img_util.c) takes its clip as s32. A negative clip x (the Widescreen talk bubble, clip -20)
# must draw the strips. The function is extracted from src/draw_img_util.c (the real code). Prints `seed6 ok`.
# Seeded fault: the extracted copy with the clip params back to u16 must not draw (checked here; it must print FAIL).
N=/tmp/seed6; rm -rf $N; mkdir -p $N
F=src/draw_img_util.c
tr -d '\r' < $F > $N/src.txt
{
cat <<'EOT'
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
typedef unsigned char u8;
typedef signed char s8;
typedef short s16;
typedef unsigned short u16;
typedef int s32;
typedef unsigned int u32;
typedef const void* IMG_PTR;
unsigned pm_call_key = 0; /* FLKRX7: the call key the draw_image_with_clipping reads at entry */
unsigned pm_call_owned = 0; /* FLK9: the owner flag draw_image_with_clipping reads at entry */
#define G_IM_FMT_CI 3
#define G_IM_SIZ_4b 0
#define G_IM_SIZ_8b 1
#define G_IM_SIZ_16b 2
#define G_TX_WRAP 0
#define G_TX_NOLOD 0
#define G_TEXRECT 0
#define ND_W0_TR(a, b, c) 0
#define ND_W1_TR(a, b, c) 0
#define ND_TR_H1(a, b) 0
#define ND_TR_H2(a, b) 0
typedef struct { s16 ulx, uly, lrx, lry; } Rect2b;
typedef struct { IMG_PTR img; s32 fmt, siz, width, height, uls, ult, lrs, lrt, cms, cmt, masks, maskt, w0, w1, hs, hd; } NdTRect;
static const NdTRect* dimg_tpl = 0;
#define nd_trect_rec(...) ((void)0)
#define nd_tex_load_tile(...) ((void)0)
#define nd_tex_load_tile_4b(...) ((void)0)
#define PM_ARECT(key, idx, x, y, w, h, stmt) do { stmt; } while (0) /* INTERP9: the anchor leaf is not under test here */
static s32 nd_calls = 0;
static s32 rc[64][4];
static s32 rs[64];
static void nd_rect_tex(s32 ulx, s32 uly, s32 lrx, s32 lry, s32 tile, s32 s, s32 t, s32 dsdx, s32 dtdy) {
    if (nd_calls < 64) { rc[nd_calls][0] = ulx; rc[nd_calls][1] = uly; rc[nd_calls][2] = lrx; rc[nd_calls][3] = lry; rs[nd_calls] = s; }
    nd_calls++;
}
EOT
sed -n '/^s32 (draw_image_with_clipping)(IMG_PTR raster, u32 width, u32 height, s32 fmt, s32 bitDepth,$/,$p' $N/src.txt | awk '{print} /^}/{exit}'
cat <<'EOT'
static int fails = 0;
static void expect_rect(s32 i, s32 x0, s32 y0, s32 x1, s32 y1, s32 s) {
    if (i >= nd_calls || rc[i][0] != x0 || rc[i][1] != y0 || rc[i][2] != x1 || rc[i][3] != y1 || rs[i] != s) fails++;
}
static void run(s16 px, s16 py, s32 cx, s32 cy, s32 cw, s32 ch) {
    nd_calls = 0;
    draw_image_with_clipping((IMG_PTR)0, 48, 56, G_IM_FMT_CI, G_IM_SIZ_4b, px, py, cx, cy, cw, ch);
}
int main(void) {
    run(40, 50, -20, 44, 360, 60);
    if (nd_calls != 2) fails++;
    expect_rect(0, 160, 200, 352, 328, 0);
    expect_rect(1, 160, 328, 352, 416, 0);
    run(40, 50, 20, 44, 280, 60);
    if (nd_calls != 2) fails++;
    expect_rect(0, 160, 200, 352, 328, 0);
    expect_rect(1, 160, 328, 352, 416, 0);
    run(-30, 50, -20, 44, 360, 60);
    if (nd_calls < 1) fails++;
    expect_rect(0, -80, 200, 72, 328, 320);
    printf(fails ? "seed6 FAIL\n" : "seed6 ok\n");
    return fails != 0;
}
EOT
} > $N/new.c
sed 's/s32 clipX, s32 clipY,/u16 clipX, u16 clipY,/; s/s32 clipWidth, s32 clipHeight) {/u16 clipWidth, u16 clipHeight) {/' $N/new.c > $N/seed.c
grep -q "u16 clipX, u16 clipY," $N/seed.c || { echo "seed6 FAIL seed copy"; exit 1; }
grep -q "^s32 (draw_image_with_clipping)(IMG_PTR raster, u32 width" $N/new.c || { echo "seed6 FAIL extract"; exit 1; }
sh 3ds/tools/hostlink.sh -m32 -w -o $N/t $N/new.c || { echo "seed6 FAIL build"; exit 1; }
sh 3ds/tools/hostlink.sh -m32 -w -o $N/ts $N/seed.c || { echo "seed6 FAIL build seed"; exit 1; }
$N/t || exit 1
$N/ts >/dev/null && { echo "seed6 seed not caught"; exit 1; }
exit 0
