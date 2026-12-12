#ifndef WINREUSE_H
#define WINREUSE_H

/* WINREUSE: the rotating windows of the file select (filemenu_update_show_with_rotation, filemenu_update_hidden_with_rotation) draw the
 * same contents on every frame of the rotation, only the quad matrix changes. The first frame of a rotation renders each window into its
 * own band of rows of an atlas image (16 bit, stride WR_ATLAS_W, WR_ATLAS_ROWS rows, one of WR_NATLAS, at the game address of the free texture
 * heap); the other frames skip the contents pass and draw the strips from the kept band. The key is the window id: no hash.
 * A band owns its rows over the whole image width, and the window is at the left edge: the strip quad of draw_box is 320 texels wide and reads
 * 160 - width / 2 texels past the window on each side (transparent in a cleared slot), so no other window may share those rows.
 * The decision is plain C (no game types) so the host test 3ds/tests/host.d/winreuse.sh runs the same file. */

#define WR_ATLAS_W 312      /* 65 to 319: the contents of a window draw on the direct path of a window image (nd_tgt_win); 8 aligned */
#define WR_ATLAS_ROWS 240
#define WR_NATLAS 2
#define WR_ATLAS_BYTES (WR_ATLAS_W * WR_ATLAS_ROWS * 2)
#define WR_GAP 1            /* clear rows under a band: the bilinear read below the last row sees clear texels, as it did in a cleared slot */
#define WR_ENTS 24

enum { WR_OLD = 0, WR_RENDER = 1, WR_KEEP = 2 };

/* The window key of the draw_box call that follows (set by render_windows, -1 for every other caller). */
extern int gBoxWinKey;

void winreuse_reset(void);
/* A rotation update function runs with updateCounter 0: the windows of the next frames are a new rotation, their old bands are void. One new generation per frame. */
void winreuse_rot_start(void);
/* Once per drawn frame, before the windows. Returns 1 when the previous frame drew no kept window: the images are released (draw_box.c emits the unpin). */
int winreuse_frame(void);
/* One draw_box call of a rotating window. addr = the address of atlas 0, sig = opacity and darkening. Returns WR_OLD (the old pass: no room),
 * WR_RENDER (render the contents into atlas *atlas at row *y; *fresh = 1: the images are new, release and pin again) or WR_KEEP (the band holds the
 * contents). *fresh = -1 with WR_OLD: the images are released first (emit the unpin). */
int winreuse_pick(int key, int w, int h, unsigned addr, unsigned sig, int* atlas, int* y, int* fresh);
/* 1 while atlas images are pinned in the backend */
int winreuse_active(void);

#endif
