#include "winreuse.h"

int gBoxWinKey = -1;

typedef struct WrEnt {
    int key, w, h, x, y;
    unsigned addr, sig, frame;
    int placed, ready; /* placed: the rectangle is assigned; ready: its contents were rendered in this generation */
} WrEnt;

static WrEnt ents[WR_ENTS];
/* the skyline of the packed rectangles: segments from left to right, each x, y (the top of the free space), w */
static int sky_x[WR_ENTS * 2 + 2], sky_y[WR_ENTS * 2 + 2], sky_w[WR_ENTS * 2 + 2], nsky;
static unsigned gen = 1, gen_frame, frame, seen_gen, collect_frame, abort_gen;
static int nent, laid, active, touched_cur, touched_last;

static void pack_clear(void) {
    nsky = 1;
    sky_x[0] = 0; sky_y[0] = 0; sky_w[0] = WR_ATLAS_W;
    nent = 0;
    laid = 0;
}

void winreuse_reset(void) {
    pack_clear();
    active = touched_cur = touched_last = 0;
    gen = 1;
    gen_frame = frame = seen_gen = collect_frame = abort_gen = 0;
}

void winreuse_rot_start(void) {
    if (gen_frame != frame) {
        gen++;
        gen_frame = frame;
    }
}

int winreuse_frame(void) {
    int release = 0;
    frame++;
    touched_last = touched_cur;
    touched_cur = 0;
    if (active && touched_last == 0) {
        active = 0;
        pack_clear();
        seen_gen = 0;
        release = 1;
    }
    return release;
}

int winreuse_active(void) { return active; }

/* skyline, bottom left: the lowest place, then the leftmost, where the rectangle with its gap fits */
static int place(int w, int h, int* x, int* y) {
    int i, j, pw = w + WR_GAP, ph = h + WR_GAP, best = -1, by = 0, bx = 0;
    if (pw > WR_ATLAS_W || ph > WR_ATLAS_H) return 0;
    for (i = 0; i < nsky; i++) {
        int top = 0, cover = 0;
        if (sky_x[i] + pw > WR_ATLAS_W) break;
        for (j = i; j < nsky && cover < pw; j++) {
            if (sky_y[j] > top) top = sky_y[j];
            cover += sky_w[j];
        }
        if (top + ph > WR_ATLAS_H) continue;
        if (best < 0 || top < by) { best = i; by = top; bx = sky_x[i]; }
    }
    if (best < 0 || nsky + 2 > WR_ENTS * 2 + 2) return 0;
    {   /* cut the segments under [bx, bx + pw) and put one segment of height by + ph there */
        int nx[WR_ENTS * 2 + 2], ny[WR_ENTS * 2 + 2], nw[WR_ENTS * 2 + 2], n = 0, end = bx + pw, inserted = 0;
        for (i = 0; i < nsky; i++) {
            int x0 = sky_x[i], x1 = sky_x[i] + sky_w[i];
            if (x1 <= bx || x0 >= end) {
                if (x0 >= end && !inserted) { nx[n] = bx; ny[n] = by + ph; nw[n] = pw; n++; inserted = 1; }
                nx[n] = x0; ny[n] = sky_y[i]; nw[n] = sky_w[i]; n++;
                continue;
            }
            if (x0 < bx) { nx[n] = x0; ny[n] = sky_y[i]; nw[n] = bx - x0; n++; }
            if (!inserted) { nx[n] = bx; ny[n] = by + ph; nw[n] = pw; n++; inserted = 1; }
            if (x1 > end) { nx[n] = end; ny[n] = sky_y[i]; nw[n] = x1 - end; n++; }
        }
        if (!inserted) { nx[n] = bx; ny[n] = by + ph; nw[n] = pw; n++; }
        for (i = 0; i < n; i++) { sky_x[i] = nx[i]; sky_y[i] = ny[i]; sky_w[i] = nw[i]; }
        nsky = n;
    }
    *x = bx;
    *y = by;
    return 1;
}

/* The windows of a rotation are not known on its first frame, and a shelf or skyline filled in draw order fails for 1 order in 5 (host test).
 * So the first frame of a generation draws with the old pass and only lists the windows. The next frame packs the list, the highest and widest
 * first (always fits for the file select), and renders each window once into its rectangle. The frames after keep. */
static int cmp_before(const WrEnt* a, const WrEnt* b) {
    return a->h > b->h || (a->h == b->h && (a->w > b->w || (a->w == b->w && a->key < b->key)));
}
static void lay_out(void) {
    int i, j;
    for (i = 1; i < nent; i++) { /* insertion sort, 24 entries at most */
        WrEnt t = ents[i];
        for (j = i - 1; j >= 0 && cmp_before(&t, &ents[j]); j--) ents[j + 1] = ents[j];
        ents[j + 1] = t;
    }
    for (i = 0; i < nent; i++) ents[i].placed = place(ents[i].w, ents[i].h, &ents[i].x, &ents[i].y);
    laid = 1;
}
/* the generation draws with the old pass from now on; the image is released */
static int give_up_new(int* fresh) { /* a changed window: the next frame lists the windows again */
    if (active) { *fresh = -1; active = 0; }
    return WR_OLD;
}
static int give_up(int* fresh) {
    if (active) { *fresh = -1; active = 0; }
    abort_gen = gen;
    return WR_OLD;
}

int winreuse_pick(int key, int w, int h, unsigned addr, unsigned sig, int* x, int* y, int* fresh) {
    int i, found = -1;
    WrEnt* e;
    *fresh = 0;
    if (key < 0 || w <= 0 || h <= 0 || abort_gen == gen) return WR_OLD;
    if (seen_gen != gen) { /* a new rotation: every rectangle is void; the old image goes (the old pass uses the same address) */
        seen_gen = gen;
        pack_clear();
        collect_frame = frame;
        if (active) { *fresh = -1; active = 0; }
    }
    for (i = 0; i < nent; i++) if (ents[i].key == key) found = i;
    if (!laid) {
        if (frame == collect_frame) { /* list the window, draw it with the old pass */
            if (found < 0 && nent < WR_ENTS) {
                e = &ents[nent++];
                e->key = key; e->w = w; e->h = h; e->addr = addr; e->sig = sig; e->frame = frame; e->placed = e->ready = 0;
            }
            return WR_OLD;
        }
        lay_out();
        found = -1;
        for (i = 0; i < nent; i++) if (ents[i].key == key) found = i;
    }
    if (found < 0) { /* a window the first frame did not list */
        if (nent >= WR_ENTS) return give_up(fresh);
        e = &ents[nent++];
        e->key = key; e->w = w; e->h = h; e->addr = addr; e->sig = sig; e->ready = 0;
        e->placed = place(w, h, &e->x, &e->y);
    } else e = &ents[found];
    if (!e->placed) return give_up(fresh);
    if (e->w != w || e->h != h || e->addr != addr) { /* the packing is void: a new generation, the old pass for a frame */
        gen++; gen_frame = frame;
        return give_up_new(fresh);
    }
    *x = e->x;
    *y = e->y;
    if (e->ready && e->sig == sig && (e->frame == frame || e->frame + 1 == frame)) {
        e->frame = frame;
        touched_cur++;
        return WR_KEEP;
    }
    e->sig = sig; e->frame = frame; e->ready = 1; /* the first frame, a changed opacity or a frame gap: the contents are drawn again */
    touched_cur++;
    if (!active) { active = 1; *fresh = 1; }
    return WR_RENDER;
}
