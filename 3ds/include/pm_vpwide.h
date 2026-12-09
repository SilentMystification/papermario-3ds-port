#ifndef PM_VPWIDE_H
#define PM_VPWIDE_H

/* WIDEVP: 1 when set_cam_viewport gives the full wide picture (0 0 320 240) for this rect.
 * wide: pm_wide. main_cam: the camera is CAM_DEFAULT or CAM_BATTLE.
 * Rects: 12 20 296 200 (PT53, the standard game view), 12 28 296 184 (title and logos, state_title_screen.c:193, state_logos.c:84),
 * and 29 20 -262 177 (the demo world, state_demo.c:247, :265). The demo width is negative: the viewport is not a 4:3 box, so
 * the wide view takes the full picture. Pure: the host test (3ds/tools/vpwide_test.c) includes this header. Native (wide 0) is never changed. */
static inline int pm_vp_wide_full(int wide, int main_cam, int x, int y, int w, int h) {
    if (!wide || !main_cam) return 0;
    if (x == 12 && y == 20 && w == 296 && h == 200) return 1;
    if (x == 12 && y == 28 && w == 296 && h == 184) return 1;
    if (x == 29 && y == 20 && w == -262 && h == 177) return 1;
    return 0;
}

/* WIDEMARGIN: the wide margin colour of a logo or banner image, from its edge pixel px (RGBA5551, the 16-bit pixel).
 * An opaque edge (bit 0 set) gives its own colour; a transparent edge gives grey16 (the colour the image sits on).
 * Returns the fill value (the 16-bit colour in both halves, as PACK_FILL_COLOR). Pure: the host test checks it. */
static inline unsigned pm_margin_fill(unsigned px, unsigned grey16) {
    unsigned c = (px & 1u) ? (px & 0xFFFFu) : (grey16 & 0xFFFFu);
    return (c << 16) | c;
}

#endif
