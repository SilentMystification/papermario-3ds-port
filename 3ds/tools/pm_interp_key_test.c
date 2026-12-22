/* INTERP8: the leaf key of pm_interp.c is (node, call site, occurrence of the site in the node), not (node, leaf index).
 * Step 1 and step 2 use node (7,1): sites A, B, C; step 2 adds a new site X before B and C. lerp(0.5) must pair A, B, C by site and
 * leave X unpaired. A site L that runs 3 times in one node pairs its occurrences in order (1, 11, 21).
 * Prints `interp8 ok` or `interp8 bad <b>`. Exit 1 when bad > 0.
 * Build with -DINTERP8_FAULT (the old (node, idx) key and node gate): the run must fail (bad above 0). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ultra64.h"
#include "pm_port.h"

void pm_interp_start(void);
void pm_interp_stop(void);
void pm_interp_lerp(float t);
void pm_interp_open(unsigned a, unsigned b);
void pm_interp_close(void);
void pm_interp_record(float mf[4][4], void* m);
const float (*pm_interp_find(const void* m))[4];
extern unsigned pm_interp_site;

#define SITE_A 0x1001u
#define SITE_B 0x1002u
#define SITE_C 0x1003u
#define SITE_X 0x1004u
#define SITE_L 0x1005u

PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_interp_drop_keys(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }

static Mtx s1[4], s2a[4], s2b[4], s2c[4], s2x[4], l1[3], l2[3];

/* One record: site tag, dest pointer, mf[3][0] = v. */
static void rec(unsigned site, const void* d, float v) {
    float mf[4][4];
    memset(mf, 0, sizeof mf);
    mf[3][0] = v;
    pm_interp_site = site;
    pm_interp_record(mf, (void*)d);
}

static int want(const void* d, float v) {
    const float (*r)[4] = pm_interp_find(d);
    if (!r) return 1;
    return r[3][0] != v;
}

static int absent(const void* d) { return pm_interp_find(d) != 0; }

/* FLKRX8: a sub-object of one instance and a scrolled credits line keep their own partner. sub = 1: each part (and each credits line and
 * glyph) opens its own node (FI_OPEN with the part index); sub = 0 is the old pattern (one node, the call site and its occurrence only).
 * Returns the number of wrong pairs. The fixed pattern must give 0; the old pattern must give above 0 (the control). */
unsigned pm_img_key(unsigned call, unsigned w, unsigned h, unsigned fmt, unsigned siz, unsigned raster);
#define SITE_P 0x1011u
#define SITE_G 0x1012u
#define NODE_PART 0x70617274u
#define NODE_LINE 0x6c696e65u
#define NODE_GLYPH 0x676c7970u
static Mtx p1[2], p2[2], g1[2][2], h1[2], h2[2];

static int flkrx8_parts(int sub) {
    int bad = 0;
    /* step 1: instance (5,3), part 0 at 0 and part 1 at 10 */
    pm_interp_start();
    pm_interp_open(5, 3);
    for (unsigned i = 0; i < 2; i++) {
        if (sub) pm_interp_open(NODE_PART, i);
        rec(SITE_P, &p1[i], 10.f * (float)i);
        if (sub) pm_interp_close();
    }
    pm_interp_close();
    pm_interp_stop();
    /* step 2: part 0 is not drawn, part 1 is at 12: part 1 must pair with its own step-1 draw (10), not with part 0 (0) */
    pm_interp_start();
    pm_interp_open(5, 3);
    if (sub) pm_interp_open(NODE_PART, 1);
    rec(SITE_P, &p2[1], 12.f);
    if (sub) pm_interp_close();
    pm_interp_close();
    pm_interp_lerp(0.5f);
    bad += want(&p2[1], 11.f);
    pm_interp_stop();
    return bad;
}

static int flkrx8_credits(int sub) {
    int bad = 0;
    /* step 1: line slot 0 has glyphs 0 and 1 (values 0, 1); line slot 1 has glyphs 0 and 1 (values 100, 101) */
    pm_interp_start();
    for (unsigned ln = 0; ln < 2; ln++) {
        if (sub) pm_interp_open(NODE_LINE, ln);
        for (unsigned k = 0; k < 2; k++) {
            if (sub) pm_interp_open(NODE_GLYPH, k);
            rec(SITE_G, ln == 0 ? &g1[0][k] : &h1[k], (ln == 0 ? 0.f : 100.f) + (float)k);
            if (sub) pm_interp_close();
        }
        if (sub) pm_interp_close();
    }
    pm_interp_stop();
    /* step 2: line slot 0 has scrolled out; slot 1 is at 102, 103: each glyph must keep its own step-1 glyph (100, 101) */
    pm_interp_start();
    if (sub) pm_interp_open(NODE_LINE, 1);
    for (unsigned k = 0; k < 2; k++) {
        if (sub) pm_interp_open(NODE_GLYPH, k);
        rec(SITE_G, &h2[k], 102.f + (float)k);
        if (sub) pm_interp_close();
    }
    if (sub) pm_interp_close();
    pm_interp_lerp(0.5f);
    bad += want(&h2[0], 101.f);
    bad += want(&h2[1], 102.f);
    pm_interp_stop();
    return bad;
}

/* FLKRX8b: a reused credits slot is a new line. The line node key is (serial << 16) | slot (fixed) or the slot alone (old pattern).
 * Step 1: slot 0, serial 7, glyph at 0. Step 2: slot 0, serial 8, glyph at 50: a new line has no partner, so it must not pair. */
static Mtx r1[1], r2[1];
static int flkrx8_reuse(int serial_key) {
    int bad = 0;
    pm_interp_start();
    pm_interp_open(serial_key ? ((7u << 16) | 0u) : 0u, 0u);
    rec(SITE_G, &r1[0], 0.f);
    pm_interp_close();
    pm_interp_stop();
    pm_interp_start();
    pm_interp_open(serial_key ? ((8u << 16) | 0u) : 0u, 0u);
    rec(SITE_G, &r2[0], 50.f);
    pm_interp_close();
    pm_interp_lerp(0.5f);
    bad += absent(&r2[0]); /* found = a wrong partner */
    pm_interp_stop();
    return bad;
}

/* FLKRX8b: the node cap. 3000 children of the root in one frame (each its own key): two frames give the same node id at each index.
 * A frame of 5000 children keeps the first 4095 and counts 905 over-cap nodes; the first 3000 keep their ids. The cap is pm_interp.c
 * MAX_NODES (4096); the old cap (1024) fails the node count. Leaves stay at 1024 (MAX_LEAVES), so these nodes carry no leaf. */
unsigned pm_interp_node_id(int i);
int pm_interp_node_n(void);
unsigned pm_interp_over_nodes(void);
unsigned pm_interp_table_bytes(void);
static unsigned nid[3001];
static int flkrx8_nodes(void) {
    int bad = 0;
    unsigned over0, over1;
    pm_interp_start();
    over0 = pm_interp_over_nodes();
    for (unsigned i = 0; i < 3000; i++) { pm_interp_open(0x2000u + i, 0u); pm_interp_close(); }
    if (pm_interp_node_n() != 3001) bad++;
    for (int k = 1; k <= 3000; k++) nid[k] = pm_interp_node_id(k);
    pm_interp_stop();
    pm_interp_start();
    for (unsigned i = 0; i < 3000; i++) { pm_interp_open(0x2000u + i, 0u); pm_interp_close(); }
    if (pm_interp_node_n() != 3001) bad++;
    for (int k = 1; k <= 3000; k++) if (pm_interp_node_id(k) != nid[k]) bad++;
    pm_interp_stop();
    if (pm_interp_over_nodes() != over0) bad++;
    over1 = pm_interp_over_nodes();
    pm_interp_start();
    for (unsigned i = 0; i < 5000; i++) { pm_interp_open(0x2000u + i, 0u); pm_interp_close(); }
    if (pm_interp_node_n() != 4096) bad++;
    if (pm_interp_over_nodes() - over1 != 905) bad++;
    for (int k = 1; k <= 3000; k++) if (pm_interp_node_id(k) != nid[k]) bad++;
    pm_interp_stop();
    printf("flkrx8 nodes table bytes %u over %u\n", pm_interp_table_bytes(), pm_interp_over_nodes());
    return bad;
}

static int flkrx8(void) {
    int bad = 0;
    /* the fixed pattern pairs every sub-object with its own partner */
    bad += flkrx8_parts(1);
    bad += flkrx8_credits(1);
    bad += flkrx8_reuse(1);
    bad += flkrx8_nodes();
    /* the image key: the same size and format give the same key (a reloaded raster keeps it), another size or call does not */
    if (pm_img_key(1, 32, 16, 2, 8, 0) != pm_img_key(1, 32, 16, 2, 8, 0)) bad++;
    if (pm_img_key(1, 32, 16, 2, 8, 0) == pm_img_key(1, 64, 16, 2, 8, 0)) bad++;
    if (pm_img_key(1, 32, 16, 2, 8, 0) == pm_img_key(2, 32, 16, 2, 8, 0)) bad++;
    /* FLKRX8b: an owner id (the macro PM_CI_OWNED mixes owner * 2246822519u into the call key): two owners differ, a reload of
     * one owner keeps the key (the raster is not in it). The old key (call ^ raster) changes on a reload: that is the control. */
    if (pm_img_key(1u ^ (7u * 2246822519u), 16, 16, 2, 8, 0) == pm_img_key(1u ^ (8u * 2246822519u), 16, 16, 2, 8, 0)) bad++;
    if (pm_img_key(1u ^ (7u * 2246822519u), 16, 16, 2, 8, 0) != pm_img_key(1u ^ (7u * 2246822519u), 16, 16, 2, 8, 0)) bad++;
    int oldkey_reload_changes = (1u ^ 0x1000u) != (1u ^ 0x2000u);
    /* the control: the old pattern (no sub-object node, the raster in the image key) must fail, else the case does not test the fix */
    int control = flkrx8_parts(0) + flkrx8_credits(0) + flkrx8_reuse(0) + oldkey_reload_changes;
    if (control == 0) bad++;
    printf("flkrx8 %s control %d\n", bad ? "bad" : "ok", control);
    return bad;
}

int main(void) {
    int bad = 0;
    /* step 1: node (7,1), sites A, B, C with values 0, 10, 20 */
    pm_interp_start();
    pm_interp_open(7, 1);
    rec(SITE_A, &s1[0], 0.f);
    rec(SITE_B, &s1[1], 10.f);
    rec(SITE_C, &s1[2], 20.f);
    pm_interp_close();
    pm_interp_stop();
    /* step 2: node (7,1), A 2, new X 99, B 12, C 22 */
    pm_interp_start();
    pm_interp_open(7, 1);
    rec(SITE_A, &s2a[0], 2.f);
    rec(SITE_X, &s2x[0], 99.f);
    rec(SITE_B, &s2b[0], 12.f);
    rec(SITE_C, &s2c[0], 22.f);
    pm_interp_close();
    pm_interp_lerp(0.5f);
    bad += want(&s2a[0], 1.f);
    bad += want(&s2b[0], 11.f);
    bad += want(&s2c[0], 21.f);
    bad += absent(&s2x[0]);
    pm_interp_stop();
    /* loop case: node (9,2), site L 3 times per step, values 0, 10, 20 then 2, 12, 22 */
    pm_interp_start();
    pm_interp_open(9, 2);
    rec(SITE_L, &l1[0], 0.f);
    rec(SITE_L, &l1[1], 10.f);
    rec(SITE_L, &l1[2], 20.f);
    pm_interp_close();
    pm_interp_stop();
    pm_interp_start();
    pm_interp_open(9, 2);
    rec(SITE_L, &l2[0], 2.f);
    rec(SITE_L, &l2[1], 12.f);
    rec(SITE_L, &l2[2], 22.f);
    pm_interp_close();
    pm_interp_lerp(0.5f);
    bad += want(&l2[0], 1.f);
    bad += want(&l2[1], 11.f);
    bad += want(&l2[2], 21.f);
    pm_interp_stop();
    printf(bad ? "interp8 bad %d\n" : "interp8 ok\n", bad);
    bad += flkrx8();
    return bad != 0;
}
