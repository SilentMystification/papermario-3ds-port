/* FLKRX2: a leaf pairs with the previous step by (node, call site, occurrence). Two objects that share one node and one call site
 * are told apart by order only, and a node keyed by a reused slot index names two objects. Each case runs the old call pattern
 * (one node for the pool, or the slot index as node key) and the new pattern (a node per object, keyed by its spawn serial).
 *   swap:   step 1 particles serial 1, 2, 3 (values 0, 10, 20). Step 2: serial 1 dies, serial 4 spawns in slot 0 (value 2), the
 *           count stays 3. Old: serial 4 pairs with serial 1 (wrong pair). New: serial 4 is unpaired, 2 and 3 pair (11, 21 at t 0.5).
 *   reuse:  effect instance in slot 0 is serial 10 (value 0), then serial 11 (value 5) in the same slot. Old: pairs (wrong). New: unpaired.
 *   same:   unchanged scene, serial 1, 2, 3 keep their objects (0, 10, 20 to 2, 12, 22). Old and new pairing output is byte-equal, and
 *           equals the lerp (1 - t) * old + t * new computed here.
 * FLKRX4 (per pooled type, the slot of a freed object reused in the same tick pair): the old key is the heap address or the slot
 *   (node name, key) as it was, the new key is the spawn serial. Seeds: object A serial 10 value 0 in the slot, object B serial 11 value 5.
 *   msg_star:      old ("msg_star", &slot), new ("msg_star", serial). MessagePrintState printer, initialize_printer.
 *   hud anchor:    old (&element, dropShadow), new ("hud_element_anchor", serial << 1 | dropShadow). HUD element, pm_anchor_begin.
 *   star_beam:     old ("star_beam_spirit", &spirit), new ("star_beam_spirit", serial). PeachStarBeamSpirit.
 *   flower_part:   old ("flower_part", &part), new ("flower_part", serial). FlowerFXData, flower_trail and flower_splash.
 *   snowfall:      old ("snowfall_part", &particle), new ("snowfall_part", serial * 256 + wrapEpoch 0). SnowfallFXData.
 *   worker:        old ("WorkerScene", slot and draw), new ("WorkerScene", serial). Worker list slot, worker.c.
 *   model, group, animator (FLKRX5): old (slot, tree id) as in model.c and animator.c, new serial << 8. See the cases in main.
 *   npc, item, entity model, actor, msg quads, shop (FLKRX6): old pointer, stack address or list index, new serial (+ quad index).
 *   effect, box, image (FLKRX7): old pointer or value (the same for two sites), new serial, call key, call key ^ raster.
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
void pm_log_w(const char* fmt, ...) { (void)fmt; }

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

/* FLKRX4: one freed slot reused by another object in the same tick pair. Step 1 opens (n1, k1) with value 0, step 2 opens (n2, k2)
 * with value 5 on the same destination. Returns 1 when the step 2 object pairs with the step 1 object (the wrong pair). */
static int typed_run(unsigned n1, unsigned k1, unsigned n2, unsigned k2) {
    int res;
    pm_interp_start();
    pm_interp_open(n1, k1);
    rec(&e1[0], 0.f);
    pm_interp_close();
    pm_interp_lerp(T_HALF);
    pm_interp_stop();
    pm_interp_start();
    pm_interp_open(n2, k2);
    rec(&e1[0], 5.f);
    pm_interp_close();
    pm_interp_lerp(T_HALF);
    res = paired(&e1[0]);
    pm_interp_stop();
    return res;
}

#define NAME_MSG 0x4001u
#define NAME_HUD 0x4002u
#define NAME_STAR 0x4003u
#define NAME_FLOWER 0x4004u
#define NAME_SNOW 0x4005u
#define NAME_WORKER 0x4006u
#define NAME_MODEL 0x4007u
#define NAME_GROUP 0x4008u
#define NAME_ANIM 0x4009u
#define NAME_MSGQ 0x400Au
#define NAME_SHOP 0x400Bu
#define NAME_NPC 0x400Cu
#define NAME_EMDL 0x400Du
#define NAME_ACTOR 0x400Eu
#define NAME_ITEM 0x400Fu
#define NAME_EFF 0x4010u
#define NAME_BOX 0x4011u
#define NAME_IMG 0x4012u
#define SITE_A 0x1A2B3C40u /* FLKRX7: call keys of two sites (PM_CALL_KEY values) */
#define SITE_B 0x9F8E7D50u
#define SLOT_ADDR ((unsigned)(uintptr_t)&e1[0])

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

    /* FLKRX4 types: the old key pairs a reused slot (the bug), the spawn serial key does not. */
    bad += typed_run(NAME_MSG, SLOT_ADDR, NAME_MSG, SLOT_ADDR) != 1;
    bad += typed_run(NAME_MSG, 10u, NAME_MSG, 11u) != 0;
    bad += typed_run(NAME_HUD, SLOT_ADDR, NAME_HUD, SLOT_ADDR) != 1;
    bad += typed_run(NAME_HUD, 10u << 1, NAME_HUD, 11u << 1) != 0;
    bad += typed_run(NAME_STAR, SLOT_ADDR, NAME_STAR, SLOT_ADDR) != 1;
    bad += typed_run(NAME_STAR, 10u, NAME_STAR, 11u) != 0;
    bad += typed_run(NAME_FLOWER, SLOT_ADDR, NAME_FLOWER, SLOT_ADDR) != 1;
    bad += typed_run(NAME_FLOWER, 10u, NAME_FLOWER, 11u) != 0;
    bad += typed_run(NAME_SNOW, SLOT_ADDR, NAME_SNOW, SLOT_ADDR) != 1;
    bad += typed_run(NAME_SNOW, 10u * 256u, NAME_SNOW, 11u * 256u) != 0;
    bad += typed_run(NAME_WORKER, 0x0F000000u, NAME_WORKER, 0x0F000000u) != 1;
    bad += typed_run(NAME_WORKER, 10u, NAME_WORKER, 11u) != 0;
    /* FLKRX5: model, group and animator. Old key = (slot, id) with the same id in the same slot: a model freed and created again
     * with the same tree id pairs. New key = the spawn serial << 8. Seeds: slot 5, id 7, serials 10 and 11. */
    bad += typed_run(NAME_MODEL, 0x40000000u | (5u << 16) | (7u << 8), NAME_MODEL, 0x40000000u | (5u << 16) | (7u << 8)) != 1;
    bad += typed_run(NAME_MODEL, 10u << 8, NAME_MODEL, 11u << 8) != 0;
    bad += typed_run(NAME_GROUP, 0xF0000000u | (5u << 16) | (7u << 8), NAME_GROUP, 0xF0000000u | (5u << 16) | (7u << 8)) != 1;
    bad += typed_run(NAME_GROUP, 10u << 8, NAME_GROUP, 11u << 8) != 0;
    bad += typed_run(NAME_ANIM, 0xB0000000u | (5u << 16) | (0u << 8), NAME_ANIM, 0xB0000000u | (5u << 16) | (0u << 8)) != 1;
    bad += typed_run(NAME_ANIM, 10u << 8, NAME_ANIM, 11u << 8) != 0;
    /* FLKRX6: render task args (npc, item, entity model, actor), msg quads (printer serial + i), shop anchors (item serial).
     * Old key = the pointer, or the stack address of quads, or the list index: the same in both steps. New key = serial. */
    bad += typed_run(NAME_NPC, SLOT_ADDR, NAME_NPC, SLOT_ADDR) != 1;
    bad += typed_run(NAME_NPC, 10u, NAME_NPC, 11u) != 0;
    bad += typed_run(NAME_ITEM, SLOT_ADDR, NAME_ITEM, SLOT_ADDR) != 1;
    bad += typed_run(NAME_ITEM, 10u, NAME_ITEM, 11u) != 0;
    bad += typed_run(NAME_EMDL, SLOT_ADDR, NAME_EMDL, SLOT_ADDR) != 1;
    bad += typed_run(NAME_EMDL, 10u, NAME_EMDL, 11u) != 0;
    bad += typed_run(NAME_ACTOR, SLOT_ADDR, NAME_ACTOR, SLOT_ADDR) != 1;
    bad += typed_run(NAME_ACTOR, 10u, NAME_ACTOR, 11u) != 0;
    bad += typed_run(NAME_MSGQ, SLOT_ADDR, NAME_MSGQ, SLOT_ADDR) != 1; /* quads, old key shown */
    bad += typed_run(NAME_MSGQ, 10u + 2u, NAME_MSGQ, 11u + 2u) != 0; /* quad 2 of printer serial 10 and 11 */
    bad += typed_run(NAME_SHOP, 3u, NAME_SHOP, 3u) != 1; /* shop list index, old key shown */
    bad += typed_run(NAME_SHOP, 10u, NAME_SHOP, 11u) != 0; /* item entity serial */
    /* FLKRX7: effect instances (pool, serial), box corners (call key per site, loop index added), images (call key ^ raster). */
    bad += typed_run(NAME_EFF, SLOT_ADDR, NAME_EFF, SLOT_ADDR) != 1; /* effect pointer, old key shown */
    bad += typed_run(NAME_EFF, 10u, NAME_EFF, 11u) != 0;
    bad += typed_run(NAME_BOX, 0u, NAME_BOX, 0u) != 1; /* drawContentsArg0 value, old key shown: two sites share it */
    bad += typed_run(SITE_A, 0u, SITE_B, 0u) != 0; /* call key: two sites never share */
    bad += typed_run(SITE_A + 16u * 0u, 0u, SITE_A + 16u * 1u, 0u) != 0; /* loop index added to the call key */
    bad += typed_run(NAME_IMG, 0u, NAME_IMG, 0u) != 1; /* image key, old key shown: same name for two sites */
    bad += typed_run(SITE_A ^ 0x1000u, 0u, SITE_B ^ 0x2000u, 0u) != 0; /* call key ^ raster for two rasters */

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
