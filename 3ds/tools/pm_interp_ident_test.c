/* FLKRX2: a leaf pairs with the previous step by (node, call site, occurrence). Two objects that share one node and one call site
 * are told apart by order only, and a node keyed by a reused slot index names two objects. Each case runs the old call pattern
 * (one node for the pool, or the slot index as node key) and the new pattern (a node per object, keyed by its spawn serial).
 *   swap:   step 1 particles serial 1, 2, 3 (values 0, 10, 20). Step 2: serial 1 dies, serial 4 spawns in slot 0 (value 2), the
 *           count stays 3. Old: serial 4 pairs with serial 1 (wrong pair). New: serial 4 is unpaired, 2 and 3 pair (11, 21 at t 0.5).
 *   reuse:  effect instance in slot 0 is serial 10 (value 0), then serial 11 (value 5) in the same slot. Old: pairs (wrong). New: unpaired.
 *   same:   unchanged scene, serial 1, 2, 3 keep their objects (0, 10, 20 to 2, 12, 22). Old and new pairing output is byte-equal, and
 *           equals the lerp (1 - t) * old + t * new computed here.
 * Prints `interp_ident ok` or `interp_ident bad <b>`. Exit 1 when bad > 0. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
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

#define SITE_P 0x2001u
#define NAME_P 0x3001u /* the particle node name (new pattern) */
#define NAME_E 0x3002u /* the effect node name (new pattern) */
#define NODE_POOL 9u /* old pattern: the pool node id */
#define T_HALF 0.5f

PmOpt pm_opt;
int pm_debug_has(const char* word) { return strcmp(word, "fps60") == 0; }
void pm_gpu_kc_cut(void) { }
void pm_interp_drop_keys(void) { }
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_log_e(const char* fmt, ...) { (void)fmt; }

typedef struct { unsigned serial; float v; void* d; } Obj;

static Mtx d1[3], d2[3], e1[1], e2[1], du1[3], du2[3], dn1[3], dn2[3];

static void mkmf(float m[4][4], float v) {
    memset(m, 0, sizeof(float) * 16);
    m[3][0] = v;
    m[0][1] = -v;
}

static void rec(void* d, float v) {
    float mf[4][4];
    mkmf(mf, v);
    pm_interp_site = SITE_P;
    pm_interp_record(mf, d);
}

/* One step of one pool. newpat: a node per object (name, serial). Else: one pool node (NODE_POOL, oldnode), the old pattern. */
static void record_pool(const Obj* o, int n, int newpat, unsigned name, unsigned oldnode) {
    int i;
    if (newpat) {
        for (i = 0; i < n; i++) {
            pm_interp_open(name, o[i].serial);
            rec(o[i].d, o[i].v);
            pm_interp_close();
        }
    } else {
        pm_interp_open(NODE_POOL, oldnode);
        for (i = 0; i < n; i++) rec(o[i].d, o[i].v);
        pm_interp_close();
    }
}

static int paired(const void* d) { return pm_interp_find(d) != 0; }

static int want(const void* d, float v) {
    const float (*r)[4] = pm_interp_find(d);
    if (!r) return 1;
    return r[3][0] != v;
}

/* Swap case. res[0] = serial 4 paired (old: 1, new: 0). res[1], res[2] = serial 2, 3 not at their lerp (0 when right). */
static void swap_run(int newpat, int res[3]) {
    Obj s1[3] = { { 1, 0.f, &d1[0] }, { 2, 10.f, &d1[1] }, { 3, 20.f, &d1[2] } };
    Obj s2[3] = { { 4, 2.f, &d2[0] }, { 2, 12.f, &d2[1] }, { 3, 22.f, &d2[2] } };
    pm_interp_start();
    record_pool(s1, 3, newpat, NAME_P, 3u);
    pm_interp_lerp(T_HALF);
    pm_interp_stop();
    pm_interp_start();
    record_pool(s2, 3, newpat, NAME_P, 3u);
    pm_interp_lerp(T_HALF);
    res[0] = paired(&d2[0]);
    res[1] = want(&d2[1], 11.f);
    res[2] = want(&d2[2], 21.f);
    pm_interp_stop();
}

/* Reuse case. res = serial 11 paired (old: 1, new: 0). The old node key is the slot tag, the same for both instances. */
static int reuse_run(int newpat) {
    Obj s1[1] = { { 10, 0.f, &e1[0] } };
    Obj s2[1] = { { 11, 5.f, &e2[0] } };
    int res;
    pm_interp_start();
    record_pool(s1, 1, newpat, NAME_E, 0x70000000u);
    pm_interp_lerp(T_HALF);
    pm_interp_stop();
    pm_interp_start();
    record_pool(s2, 1, newpat, NAME_E, 0x70000000u);
    pm_interp_lerp(T_HALF);
    res = paired(&e2[0]);
    pm_interp_stop();
    return res;
}

/* Address case (FLKRX3): a heap block at one address holds serial 10, then serial 11 (value 5). The old key is the address
 * (uintptr), the same for both instances. Old: the new instance pairs with the old one (wrong). New key (serial): unpaired. */
static int addr_run(int newkey) {
    Obj s1[1] = { { 10, 0.f, &e1[0] } };
    Obj s2[1] = { { 11, 5.f, &e1[0] } };
    unsigned key1 = newkey ? 10u : (unsigned)(uintptr_t)&e1[0];
    unsigned key2 = newkey ? 11u : (unsigned)(uintptr_t)&e1[0];
    int res;
    pm_interp_start();
    pm_interp_open(NAME_E, key1);
    rec(s1[0].d, s1[0].v);
    pm_interp_close();
    pm_interp_lerp(T_HALF);
    pm_interp_stop();
    pm_interp_start();
    pm_interp_open(NAME_E, key2);
    rec(s2[0].d, s2[0].v);
    pm_interp_close();
    pm_interp_lerp(T_HALF);
    res = paired(&e1[0]);
    pm_interp_stop();
    return res;
}

/* Unchanged case: out[i] = the pairing output of dest i after step 2. Values of step 1 and step 2 per object. */
static void same_run(int newpat, Mtx* a1, Mtx* a2, float out[3][16]) {
    Obj s1[3] = { { 1, 0.f, &a1[0] }, { 2, 10.f, &a1[1] }, { 3, 20.f, &a1[2] } };
    Obj s2[3] = { { 1, 2.f, &a2[0] }, { 2, 12.f, &a2[1] }, { 3, 22.f, &a2[2] } };
    int i;
    pm_interp_start();
    record_pool(s1, 3, newpat, NAME_P, 3u);
    pm_interp_lerp(T_HALF);
    pm_interp_stop();
    pm_interp_start();
    record_pool(s2, 3, newpat, NAME_P, 3u);
    pm_interp_lerp(T_HALF);
    for (i = 0; i < 3; i++) {
        const float (*r)[4] = pm_interp_find(&a2[i]);
        if (r) memcpy(out[i], r, sizeof out[i]);
        else memset(out[i], 0, sizeof out[i]);
    }
    pm_interp_stop();
}

int main(void) {
    int bad = 0, res[3], i, j;
    float out_old[3][16], out_new[3][16], exp[3][16];
    float v1[3] = { 0.f, 10.f, 20.f }, v2[3] = { 2.f, 12.f, 22.f };
    float m1[4][4], m2[4][4];

    /* swap: the old pattern pairs serial 4 with serial 1 (the bug). The new pattern pairs 2 and 3 only. */
    swap_run(0, res);
    bad += res[0] != 1 || res[1] != 0 || res[2] != 0; /* the old bug is shown on this input */
    swap_run(1, res);
    bad += res[0] != 0;
    bad += res[1] != 0;
    bad += res[2] != 0;

    /* reuse: the old slot key pairs the new instance with the old one (the bug). The new key does not. */
    bad += reuse_run(0) != 1;
    bad += reuse_run(1) != 0;

    /* addr: the address key pairs a reused block (the bug). The serial key does not. */
    bad += addr_run(0) != 1;
    bad += addr_run(1) != 0;

    /* same: unchanged scene, old and new pairing output are byte-equal and equal the lerp formula. */
    same_run(0, du1, du2, out_old);
    same_run(1, dn1, dn2, out_new);
    for (i = 0; i < 3; i++) {
        mkmf(m1, v1[i]);
        mkmf(m2, v2[i]);
        for (j = 0; j < 16; j++) {
            /* the same expression as pm_interp_lerp */
            exp[i][j] = (1.f - T_HALF) * ((float*)m1)[j] + T_HALF * ((float*)m2)[j];
        }
        bad += memcmp(out_old[i], out_new[i], sizeof out_old[i]) != 0;
        bad += memcmp(out_new[i], exp[i], sizeof exp[i]) != 0;
    }

    printf(bad ? "interp_ident bad %d\n" : "interp_ident ok\n", bad);
    return bad != 0;
}
