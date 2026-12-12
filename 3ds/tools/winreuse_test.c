/* WINREUSE host test: src/winreuse.c (the file the game builds) on the real file select window set. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "winreuse.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("winreuse FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct { int key, w, h; } Win;
#define NW 14
#define ADDR 0x80100000u
#define SIG (255u << 8)
/* The 14 windows of a file select rotation (filemenu_main.c): title 211 wide at the widest, stereo, mono, three options 88 wide, four bodies 130,
 * four slot titles 124. extra widens the wide ones (a language with a larger OFFSET_WIDTH). */
static void set(int extra, Win* out) {
    Win t[NW] = { {1,211+extra,25}, {2,68,20}, {3,68,20}, {4,88+extra,16}, {5,88+extra,16}, {6,88+extra,16},
                  {7,130+extra,54}, {8,130+extra,54}, {9,130+extra,54}, {10,130+extra,54},
                  {11,124+extra,15}, {12,124+extra,15}, {13,124+extra,15}, {14,124+extra,15} };
    memcpy(out, t, sizeof t);
}
static int overlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    return ax < bx + bw + WR_GAP && bx < ax + aw + WR_GAP && ay < by + bh + WR_GAP && by < ay + ah + WR_GAP;
}
static int pick(const Win* w, int* x, int* y, int* fresh) { return winreuse_pick(w->key, w->w, w->h, ADDR, SIG, x, y, fresh); }
static void shuffle(Win* o, int seed) {
    int k;
    srand((unsigned)seed + 1u);
    for (k = NW - 1; k > 0; k--) { int r = rand() % (k + 1); Win t = o[k]; o[k] = o[r]; o[r] = t; }
}
/* frames of one rotation in draw order o: frame 0 old pass, frame 1 render, the rest keep. Fills px, py. Returns 0 on a failed check. */
static int rotation(const Win* o, int frames, int* px, int* py) {
    int f, i, x, y, fresh, before = fails;
    for (f = 0; f < frames; f++) {
        winreuse_frame();
        if (f == 0) winreuse_rot_start();
        for (i = 0; i < NW; i++) {
            int m = pick(&o[i], &x, &y, &fresh);
            if (f == 0) CHECK(m == WR_OLD && fresh <= 0, "frame 0 window %d mode %d fresh %d", o[i].key, m, fresh);
            else if (f == 1) {
                CHECK(m == WR_RENDER, "frame 1 window %d mode %d", o[i].key, m);
                CHECK(fresh == (i == 0), "frame 1 window %d fresh %d", o[i].key, fresh);
                px[i] = x; py[i] = y;
            } else { CHECK(m == WR_KEEP && fresh == 0, "frame %d window %d mode %d", f, o[i].key, m); CHECK(x == px[i] && y == py[i], "frame %d window %d moved", f, o[i].key); }
            if (fails > before + 20) return 0;
        }
    }
    return fails == before;
}

int main(void) {
    Win w[NW], o[NW];
    int px[NW], py[NW], i, j, x, y, fresh, seed, extra, m;

    /* 1: the default set, 16 frames */
    winreuse_reset();
    set(0, w);
    rotation(w, 16, px, py);
    CHECK(winreuse_active(), "atlas not active after a rotation");
    for (i = 0; i < NW; i++) {
        CHECK(px[i] >= 0 && py[i] >= 0 && px[i] + w[i].w + WR_GAP <= WR_ATLAS_W && py[i] + w[i].h + WR_GAP <= WR_ATLAS_H, "window %d outside the atlas (%d,%d)", w[i].key, px[i], py[i]);
        for (j = i + 1; j < NW; j++) CHECK(!overlap(px[i], py[i], w[i].w, w[i].h, px[j], py[j], w[j].w, w[j].h), "windows %d and %d overlap", w[i].key, w[j].key);
    }

    /* 2: the release comes with the first frame without a kept window, once */
    CHECK(winreuse_frame() == 0, "release one frame early");
    CHECK(winreuse_frame() == 1, "no release after a frame without windows");
    CHECK(!winreuse_active(), "still active after release");
    CHECK(winreuse_frame() == 0, "second release");

    /* 3: a new rotation after the release starts with the old pass again, then renders once more with a fresh image */
    winreuse_rot_start();
    for (i = 0; i < NW; i++) CHECK(pick(&w[i], &x, &y, &fresh) == WR_OLD && fresh == 0, "restart frame 0 window %d", w[i].key);
    winreuse_frame();
    for (i = 0; i < NW; i++) { m = pick(&w[i], &x, &y, &fresh); CHECK(m == WR_RENDER && fresh == (i == 0), "restart frame 1 window %d mode %d fresh %d", w[i].key, m, fresh); }
    winreuse_frame();
    for (i = 0; i < NW; i++) CHECK(pick(&w[i], &x, &y, &fresh) == WR_KEEP, "keep before back to back restart %d", w[i].key);

    /* 4: a new rotation on the very next frame (hide after show): the image is released before the old pass, once */
    winreuse_frame();
    winreuse_rot_start();
    for (i = 0; i < NW; i++) { m = pick(&w[i], &x, &y, &fresh); CHECK(m == WR_OLD && fresh == (i == 0 ? -1 : 0), "back to back frame 0 window %d mode %d fresh %d", w[i].key, m, fresh); }
    winreuse_frame();
    for (i = 0; i < NW; i++) { m = pick(&w[i], &x, &y, &fresh); CHECK(m == WR_RENDER && fresh == (i == 0), "back to back frame 1 window %d mode %d fresh %d", w[i].key, m, fresh); }

    /* 5: opacity change and a frame gap render again in place; a changed size or address starts a new generation; the same call twice in a frame keeps */
    winreuse_frame();
    for (i = 0; i < NW; i++) CHECK(pick(&w[i], &x, &y, &fresh) == WR_KEEP, "keep %d", w[i].key);
    CHECK(winreuse_pick(7, 130, 54, ADDR, SIG, &x, &y, &fresh) == WR_KEEP, "keep 7 twice in a frame");
    winreuse_frame();
    for (i = 0; i < NW; i++) {
        m = winreuse_pick(w[i].key, w[i].w, w[i].h, ADDR, w[i].key == 7 ? 128u << 8 : SIG, &x, &y, &fresh);
        CHECK(m == (w[i].key == 7 ? WR_RENDER : WR_KEEP) && fresh == 0, "opacity change window %d mode %d", w[i].key, m);
    }
    winreuse_frame(); /* window 7 is not drawn for a frame, the others are */
    for (i = 0; i < NW; i++) if (w[i].key != 7) CHECK(pick(&w[i], &x, &y, &fresh) == WR_KEEP, "keep %d in the gap frame", w[i].key);
    winreuse_frame();
    for (i = 0; i < NW; i++) {
        m = winreuse_pick(w[i].key, w[i].w, w[i].h, ADDR, w[i].key == 7 ? 128u << 8 : SIG, &x, &y, &fresh);
        CHECK(m == (w[i].key == 7 ? WR_RENDER : WR_KEEP) && fresh == 0, "frame gap window %d mode %d", w[i].key, m);
    }
    winreuse_frame();
    CHECK(winreuse_pick(7, 131, 54, ADDR, 128u << 8, &x, &y, &fresh) == WR_OLD && fresh == -1, "size change: image released, old pass");
    CHECK(winreuse_pick(8, 130, 54, ADDR, SIG, &x, &y, &fresh) == WR_OLD && fresh == 0, "size change: next window lists");
    CHECK(winreuse_pick(-1, 10, 10, ADDR, 0, &x, &y, &fresh) == WR_OLD, "no key is the old pass");

    /* 6: capacity: any draw order of the 14 windows, at three width margins, gets a rectangle for each, none overlapping, the full rotation keeps */
    for (extra = 0; extra <= 24; extra += 12) {
        for (seed = 0; seed < 2000; seed++) {
            winreuse_reset();
            set(extra, o);
            shuffle(o, seed);
            if (!rotation(o, 4, px, py)) { printf("winreuse FAIL capacity: extra %d seed %d\n", extra, seed); return 1; }
            for (i = 0; i < NW; i++) for (j = i + 1; j < NW; j++)
                if (overlap(px[i], py[i], o[i].w, o[i].h, px[j], py[j], o[j].w, o[j].h)) { printf("winreuse FAIL overlap: extra %d seed %d\n", extra, seed); return 1; }
            for (i = 0; i < NW; i++)
                if (px[i] + o[i].w + WR_GAP > WR_ATLAS_W || py[i] + o[i].h + WR_GAP > WR_ATLAS_H) { printf("winreuse FAIL outside: extra %d seed %d\n", extra, seed); return 1; }
        }
    }

    /* 7: a set that does not fit gives the image up and the generation draws with the old pass */
    winreuse_reset(); winreuse_frame(); winreuse_rot_start();
    CHECK(winreuse_pick(1, 300, 230, ADDR, 0, &x, &y, &fresh) == WR_OLD, "big window frame 0");
    CHECK(winreuse_pick(2, 300, 230, ADDR, 0, &x, &y, &fresh) == WR_OLD, "big window 2 frame 0");
    winreuse_frame();
    CHECK(winreuse_pick(1, 300, 230, ADDR, 0, &x, &y, &fresh) == WR_RENDER, "big window 1 renders");
    CHECK(winreuse_pick(2, 300, 230, ADDR, 0, &x, &y, &fresh) == WR_OLD && fresh == -1, "big window 2 does not fit: image released");
    CHECK(winreuse_pick(1, 300, 230, ADDR, 0, &x, &y, &fresh) == WR_OLD && fresh == 0, "after the give up all are old");

    if (fails) return 1;
    printf("winreuse ok\n");
    return 0;
}
