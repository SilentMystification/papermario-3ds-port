#ifndef WINREUSE_H
#define WINREUSE_H

/* WINREUSE: the rotating windows of the file select (filemenu_update_show_with_rotation, filemenu_update_hidden_with_rotation) draw the
 * same contents on every frame of the rotation, only the quad matrix changes. The first frame of a rotation renders each window into its
 * own rectangle of one 320 x 240 image (the atlas, 16 bit, stride WR_ATLAS_W, game address of the free texture heap). The frame before it only lists
 * the windows (old pass), so the rectangles are packed with all sizes known. The other frames skip the contents pass and draw the strips from the kept rectangle. The key is the window id: no hash. The decision is plain C (no game types)
 * so the host test 3ds/tests/host.d/winreuse.sh runs the same file. draw_box.c emits the passes, pm_gpu.c keeps the image between frames. */

#define WR_ATLAS_W 312 /* 65 to 319: the contents of a window draw on the direct path of a window image (nd_tgt_win); 8 aligned */
#define WR_ATLAS_H 240
#define WR_ATLAS_BYTES (WR_ATLAS_W * WR_ATLAS_H * 2)
#define WR_GAP 1    /* clear texels at the right and the bottom of a rectangle: the bilinear read of a window edge sees clear texels, as it did in a cleared slot */
#define WR_ENTS 24

enum { WR_OLD = 0, WR_RENDER = 1, WR_KEEP = 2 };

/* The window key of the draw_box call that follows (set by render_windows, -1 for every other caller). */
extern int gBoxWinKey;

void winreuse_reset(void);
/* A rotation update function runs with updateCounter 0: the windows of the next frames are a new rotation, their old rectangles are void. One new generation per frame. */
void winreuse_rot_start(void);
/* Once per drawn frame, before the windows. Returns 1 when the previous frame drew no kept window: the image is released (draw_box.c emits the unpin). */
int winreuse_frame(void);
/* One draw_box call of a rotating window. addr = the atlas address, sig = opacity and darkening. Returns WR_OLD (the old pass: the first frame of a
 * rotation, which lists the windows, or no room), WR_RENDER (render the contents at *x, *y; *fresh = 1: the image is new, emit pin and clear) or WR_KEEP
 * (the rectangle at *x, *y holds the contents). *fresh = -1 with WR_OLD: the atlas image is released first (emit the unpin). */
int winreuse_pick(int key, int w, int h, unsigned addr, unsigned sig, int* x, int* y, int* fresh);
/* 1 while an atlas image is pinned in the backend */
int winreuse_active(void);

#endif
