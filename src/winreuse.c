#include "winreuse.h"

int gBoxWinKey = -1;

typedef struct WrEnt {
    int key, w, h, atlas, y;
    unsigned addr, sig, frame;
    int used, ready; /* ready: its contents were rendered in this generation */
} WrEnt;

static WrEnt ents[WR_ENTS];
static int next_y[WR_NATLAS]; /* the first free row of each atlas */
static unsigned gen = 1, gen_frame, frame, seen_gen, abort_gen;
static int active, touched_cur, touched_last;

static void pack_clear(void) {
    int i;
    for (i = 0; i < WR_ENTS; i++) ents[i].used = 0;
    for (i = 0; i < WR_NATLAS; i++) next_y[i] = 0;
}

void winreuse_reset(void) {
    pack_clear();
    active = touched_cur = touched_last = 0;
    gen = 1;
    gen_frame = frame = seen_gen = abort_gen = 0;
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

/* the first atlas with rows left, the bands one under the other: any order of the windows of the file select (403 rows with the gaps) fits 2 x 240 rows */
static int place(int h, int* atlas, int* y) {
    int a;
    if (h + WR_GAP > WR_ATLAS_ROWS) return 0;
    for (a = 0; a < WR_NATLAS; a++) {
        if (next_y[a] + h + WR_GAP <= WR_ATLAS_ROWS) {
            *atlas = a;
            *y = next_y[a];
            next_y[a] += h + WR_GAP;
            return 1;
        }
    }
    return 0;
}

/* the generation draws with the old pass from now on; the images are released */
static int give_up(int* fresh) {
    if (active) { *fresh = -1; active = 0; }
    abort_gen = gen;
    return WR_OLD;
}

int winreuse_pick(int key, int w, int h, unsigned addr, unsigned sig, int* atlas, int* y, int* fresh) {
    int i, found = -1;
    WrEnt* e;
    *fresh = 0;
    if (key < 0 || w <= 0 || h <= 0 || w > WR_ATLAS_W || abort_gen == gen) return WR_OLD;
    if (seen_gen != gen) { /* a new rotation: every band is void, the images are cleared and pinned again */
        seen_gen = gen;
        pack_clear();
        if (active) *fresh = 1;
    }
    for (i = 0; i < WR_ENTS; i++) if (ents[i].used && ents[i].key == key) found = i;
    if (found >= 0 && (ents[found].w != w || ents[found].h != h || ents[found].addr != addr)) {
        /* a window changed: the packing is void, a new generation (every window renders again) */
        gen++; gen_frame = frame; seen_gen = gen;
        pack_clear();
        if (active) *fresh = 1;
        found = -1;
    }
    if (found < 0) {
        for (i = 0; i < WR_ENTS && ents[i].used; i++) {}
        if (i >= WR_ENTS) return give_up(fresh);
        e = &ents[i];
        if (!place(h, &e->atlas, &e->y)) return give_up(fresh);
        e->used = 1; e->key = key; e->w = w; e->h = h; e->addr = addr; e->ready = 0;
    } else e = &ents[found];
    *atlas = e->atlas;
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
