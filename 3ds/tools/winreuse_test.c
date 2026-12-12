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
 * four slot titles 124. */
static void set(Win* out) {
    Win t[NW] = { {1,211,25}, {2,68,20}, {3,68,20}, {4,88,16}, {5,88,16}, {6,88,16},
                  {7,130,54}, {8,130,54}, {9,130,54}, {10,130,54},
                  {11,124,15}, {12,124,15}, {13,124,15}, {14,124,15} };
    memcpy(out, t, sizeof t);
}
static int overlap(int aa, int ay, int ah, int ba, int by, int bh) { return aa == ba && ay < by + bh + WR_GAP && by < ay + ah + WR_GAP; }
static int pick(const Win* w, int* a, int* y, int* fresh) { return winreuse_pick(w->key, w->w, w->h, ADDR, SIG, a, y, fresh); }
static void shuffle(Win* o, int seed) {
    int k;
    srand((unsigned)seed + 1u);
    for (k = NW - 1; k > 0; k--) { int r = rand() % (k + 1); Win t = o[k]; o[k] = o[r]; o[r] = t; }
}
/* frames of one rotation in draw order o: frame 0 renders (the first window with fresh), the rest keep. Fills pa, py. Returns 0 on a failed check. */
static int rotation(const Win* o, int frames, int* pa, int* py) {
    int f, i, a, y, fresh, before = fails;
    for (f = 0; f < frames; f++) {
        winreuse_frame();
        if (f == 0) winreuse_rot_start();
        for (i = 0; i < NW; i++) {
            int m = pick(&o[i], &a, &y, &fresh);
            if (f == 0) {
                CHECK(m == WR_RENDER, "frame 0 window %d mode %d", o[i].key, m);
                CHECK(fresh == (i == 0), "frame 0 window %d fresh %d", o[i].key, fresh);
                pa[i] = a; py[i] = y;
            } else { CHECK(m == WR_KEEP && fresh == 0, "frame %d window %d mode %d", f, o[i].key, m); CHECK(a == pa[i] && y == py[i], "frame %d window %d moved", f, o[i].key); }
            if (fails > before + 20) return 0;
        }
    }
    return fails == before;
}
static void bands_ok(const Win* w, const int* pa, const int* py, const char* what, int seed) {
    int i, j;
    for (i = 0; i < NW; i++) {
        if (pa[i] < 0 || pa[i] >= WR_NATLAS || py[i] < 0 || py[i] + w[i].h + WR_GAP > WR_ATLAS_ROWS) { printf("winreuse FAIL %s: window %d outside (%d,%d) seed %d\n", what, w[i].key, pa[i], py[i], seed); fails++; }
        for (j = i + 1; j < NW; j++) if (overlap(pa[i], py[i], w[i].h, pa[j], py[j], w[j].h)) { printf("winreuse FAIL %s: windows %d and %d share rows, seed %d\n", what, w[i].key, w[j].key, seed); fails++; }
    }
}

int main(void) {
    Win w[NW], o[NW];
    int pa[NW], py[NW], i, a, y, fresh, seed, m;

    /* 1: the default set, 16 frames */
    winreuse_reset();
    set(w);
    rotation(w, 16, pa, py);
    CHECK(winreuse_active(), "atlas not active after a rotation");
    bands_ok(w, pa, py, "default", 0);

    /* 2: the release comes with the first frame without a kept window, once */
    CHECK(winreuse_frame() == 0, "release one frame early");
    CHECK(winreuse_frame() == 1, "no release after a frame without windows");
    CHECK(!winreuse_active(), "still active after release");
    CHECK(winreuse_frame() == 0, "second release");

    /* 3: a new rotation after the release renders again with a fresh image */
    winreuse_rot_start();
    for (i = 0; i < NW; i++) { m = pick(&w[i], &a, &y, &fresh); CHECK(m == WR_RENDER && fresh == (i == 0), "restart window %d mode %d fresh %d", w[i].key, m, fresh); }
    winreuse_frame();
    for (i = 0; i < NW; i++) CHECK(pick(&w[i], &a, &y, &fresh) == WR_KEEP, "keep before back to back restart %d", w[i].key);

    /* 4: a new rotation on the very next frame (hide after show): every window renders again, one release and clear */
    winreuse_frame();
    winreuse_rot_start();
    for (i = 0; i < NW; i++) { m = pick(&w[i], &a, &y, &fresh); CHECK(m == WR_RENDER && fresh == (i == 0), "back to back window %d mode %d fresh %d", w[i].key, m, fresh); }

    /* 5: opacity change and a frame gap render again in place; a changed size starts a new generation; the same call twice in a frame keeps */
    winreuse_frame();
    for (i = 0; i < NW; i++) CHECK(pick(&w[i], &a, &y, &fresh) == WR_KEEP, "keep %d", w[i].key);
    CHECK(winreuse_pick(7, 130, 54, ADDR, SIG, &a, &y, &fresh) == WR_KEEP, "keep 7 twice in a frame");
    winreuse_frame();
    for (i = 0; i < NW; i++) {
        m = winreuse_pick(w[i].key, w[i].w, w[i].h, ADDR, w[i].key == 7 ? 128u << 8 : SIG, &a, &y, &fresh);
        CHECK(m == (w[i].key == 7 ? WR_RENDER : WR_KEEP) && fresh == 0, "opacity change window %d mode %d", w[i].key, m);
    }
    winreuse_frame(); /* window 7 is not drawn for a frame, the others are */
    for (i = 0; i < NW; i++) if (w[i].key != 7) CHECK(pick(&w[i], &a, &y, &fresh) == WR_KEEP, "keep %d in the gap frame", w[i].key);
    winreuse_frame();
    for (i = 0; i < NW; i++) {
        m = winreuse_pick(w[i].key, w[i].w, w[i].h, ADDR, w[i].key == 7 ? 128u << 8 : SIG, &a, &y, &fresh);
        CHECK(m == (w[i].key == 7 ? WR_RENDER : WR_KEEP) && fresh == 0, "frame gap window %d mode %d", w[i].key, m);
    }
    winreuse_frame();
    CHECK(winreuse_pick(7, 131, 54, ADDR, 128u << 8, &a, &y, &fresh) == WR_RENDER && fresh == 1, "size change: new generation, images cleared");
    CHECK(winreuse_pick(8, 130, 54, ADDR, SIG, &a, &y, &fresh) == WR_RENDER && fresh == 0, "size change: next window renders");
    CHECK(winreuse_pick(-1, 10, 10, ADDR, 0, &a, &y, &fresh) == WR_OLD, "no key is the old pass");

    /* 6: capacity: any draw order of the 14 windows gets a band for each, no two bands share rows, the full rotation keeps */
    for (seed = 0; seed < 5000; seed++) {
        winreuse_reset();
        set(o);
        shuffle(o, seed);
        if (!rotation(o, 4, pa, py)) { printf("winreuse FAIL capacity: seed %d\n", seed); return 1; }
        bands_ok(o, pa, py, "capacity", seed);
        if (fails) return 1;
    }

    /* 7: windows that do not fit give the images up and the generation draws with the old pass */
    winreuse_reset(); winreuse_frame(); winreuse_rot_start();
    CHECK(winreuse_pick(1, 300, 200, ADDR, 0, &a, &y, &fresh) == WR_RENDER, "big window 1 renders");
    CHECK(winreuse_pick(2, 300, 200, ADDR, 0, &a, &y, &fresh) == WR_RENDER, "big window 2 renders in atlas 1");
    CHECK(winreuse_pick(3, 300, 200, ADDR, 0, &a, &y, &fresh) == WR_OLD && fresh == -1, "big window 3 does not fit: images released");
    CHECK(winreuse_pick(1, 300, 200, ADDR, 0, &a, &y, &fresh) == WR_OLD && fresh == 0, "after the give up all are old");
    CHECK(winreuse_pick(4, 400, 20, ADDR, 0, &a, &y, &fresh) == WR_OLD, "wider than the atlas");

    if (fails) return 1;
    printf("winreuse ok\n");
    return 0;
}
