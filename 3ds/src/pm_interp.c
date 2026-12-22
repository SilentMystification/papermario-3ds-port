#define PM_GU_NO_SITE
/* F06-2: pm_interp_lerp(t) pairs this frame with the previous one (same node id, same leaf count, same leaf index) and builds
 * a table: dest Mtx* -> lerped MtxF (res = (1 - t) * old + t * new). Unpaired leaves are not in the table. the former pm_gbi.c nd_xf_load reads it.
 * F06-1: frame interpolation record (PaperBoat method, FrameInterpolation.cpp). Switch `fps60` / pm_opt.fps60, read at the first start.
 * Every guMtxF2L between pm_interp_start and pm_interp_stop adds a leaf (node id, leaf index, dest Mtx*, MtxF).
 * Node id = hash(parent id, a, b, occurrence index). Root node "game_logic". No picture change. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ultra64.h"
#include "pm_port.h"

/* Sizes: leaf peak 297 (F06-1, toad and mac_00 start), 49 in the toad smoke (F06-2v). F06-3 adds one node per model, entity,
 * render task and effect: the tables are larger. The overflow count is in the f06 rec log line. */
#define MAX_LEAVES 1024
#define MAX_NODES 4096 /* FLKRX8b: was 1024; the loops of the effects open one node per part (79 loops) */
#define MAX_DEPTH 16
#define RT_BITS 11 /* 2048 slots, 2 x MAX_LEAVES */
#define RT_SIZE (1 << RT_BITS)
#define PT_SIZE 2048
#define NT_SIZE (2 * MAX_NODES) /* FLKRX8b: 2 x MAX_NODES, the open addressing needs free slots */
#define OT_BITS 13 /* FLKRX8b: OT_SIZE = 2^OT_BITS = 2 x MAX_NODES (GD1 occurrence table) */
#define OT_SIZE (2 * MAX_NODES)
_Static_assert((1 << OT_BITS) == OT_SIZE, "OT_BITS must match OT_SIZE");
#define SO_N 2048 /* INTERP8: site table, 2 x MAX_LEAVES */

typedef struct {
    unsigned node, idx;
    unsigned site, socc; /* INTERP8: call site and its occurrence */
    int ni;
    unsigned cnt; /* FLKRX: the occurrences of (node, site) in the step (site_cnt) */
    Mtx* dest;
    float mf[4][4];
} Leaf;

typedef struct {
    unsigned id, parent, a, b, nleaves;
} Node;

unsigned pm_interp_site; /* INTERP8: call site of the next leaf, set by the tagged gu writers (gu.h, pm_interp_fi.h) */
int pm_interp_on = -1;
int pm_interp_want = -1; /* F11-10: the Options row asks for on or off, applied at the next step start (never inside a step or a draw) */
int pm_interp_repl;
int pm_interp_skip; /* F06-5: set by pm_frame_loop when the last step took more than 2 vblanks */
static unsigned nskip;
void pm_interp_skip_count(void) { nskip++; }
/* FLKRX2: a spawn serial (never 0). A leaf pairs by (node, site, occurrence), so two objects that share one node and one call site are
 * told apart by order only: a draw that dies and one that spawns in the same step pair the wrong matrices. An object drawn from a pool
 * or a reused slot or heap block takes a serial at spawn and opens its own node with it (FI_OPEN(name, serial)). A new object then has
 * another node id and does not pair with the old one. */
static unsigned serial_n;
unsigned pm_interp_serial(void) { return ++serial_n ? serial_n : ++serial_n; }
/* The tables sit on the heap and exist only with fps60. A 700 KB BSS growth moved gDisplayContext past 0x01400000, the end of the
 * is_host range in the former pm_gbi.c: the background list was then "bad dl" and the picture changed with the switch off. */
static Leaf *leaves, *pleaves;
static Node *nodes, *pnodes;
typedef struct { const Mtx* key; int idx; } RT;
static RT* rtab;
static float (*repl)[4][4];
static short* ptab; /* prev leaf index + 1 by hash(node, idx) */
static short* ntab; /* prev node index + 1 by node id */
static short* otab; /* GD1: index + 1 of the last node with this (parent, a, b) */
static unsigned short* nocc; /* GD1: occurrence of each node */
typedef struct { unsigned node, site, gen, n; } SO; /* INTERP8: gen = frames + 1 of the step that owns the slot */
static SO* sotab;
/* INTERP2: vertex pairs. pm_interp_vtx (core 1, record time) keeps copies of the vertices drawn this step and the step before. pm_interp_lerp(t)
 * builds a lerped copy per slot, pm_interp_vfind (core 0, t = 0.5 walk) hands the copy to a vertex load that lies inside the slot. */
#define VSLOTS 4
#define VMAX 256
typedef struct { const Vtx* base; unsigned n; } VSlot;
static VSlot vslot[VSLOTS];
static VSlot vslot_w[VSLOTS]; static int nvslot_w; static unsigned vdrop; /* INTERP7: the walker copy of the table (core 0), and the count of dropped vtx */
static Vtx* vmem; /* per slot: VMAX cur, VMAX prev, VMAX out */
static int nvslot, vlerped;
static unsigned vsubst, vlog;
static int skipped, nleaf, nnode, depth, recording, pnleaf, pnnode;
static int stack[MAX_DEPTH];
static unsigned frames, tot_leaves, tot_nodes, peak, peak_nodes, over_leaves, over_nodes, pair_leaves, pair_total;

/* FLKRX8b: the bytes of the record tables (one malloc at the first start with fps60). The host unit prints it. */
unsigned pm_interp_table_bytes(void) {
    return (unsigned)(2 * MAX_LEAVES * sizeof(Leaf) + 2 * MAX_NODES * sizeof(Node) + RT_SIZE * sizeof(RT) +
                      MAX_LEAVES * 64 + (PT_SIZE + NT_SIZE) * sizeof(short) + OT_SIZE * sizeof(short) + MAX_NODES * sizeof(unsigned short) +
                      VSLOTS * VMAX * 3 * sizeof(Vtx) + SO_N * sizeof(SO));
}
unsigned pm_interp_over_nodes(void) { return over_nodes; } /* FLKRX8b: the nodes that did not fit (cumulative), for the host unit */

static unsigned hash4(unsigned p, unsigned a, unsigned b, unsigned occ) {
    unsigned h = 2166136261u;
    unsigned v[4] = { p, a, b, occ };
    for (int i = 0; i < 4; i++) h = (h ^ v[i]) * 16777619u, h ^= h >> 15;
    return h;
}

static unsigned occ_slot(unsigned p, unsigned a, unsigned b) { return ((p * 2654435761u) ^ (a * 2246822519u) ^ (b * 3266489917u)) >> (32 - OT_BITS); }

void pm_interp_open(unsigned a, unsigned b) {
    if (!recording) return;
    if (nnode >= MAX_NODES || depth >= MAX_DEPTH - 1) { skipped++; over_nodes++; return; } /* close must pair with it */
    unsigned parent = nodes[stack[depth]].id, occ = 0, h = occ_slot(parent, a, b);
    for (; otab[h]; h = (h + 1u) & (OT_SIZE - 1u)) { /* GD1: the slot of this key, or the first free slot */
        const int k = otab[h] - 1;
        if (nodes[k].parent == parent && nodes[k].a == a && nodes[k].b == b) { occ = nocc[k] + 1u; break; }
    }
    otab[h] = (short)(nnode + 1);
    nocc[nnode] = (unsigned short)occ;
    nodes[nnode] = (Node){ hash4(parent, a, b, occ), parent, a, b, 0 };
    stack[++depth] = nnode++;
}

void pm_interp_close(void) {
    if (!recording) return;
    if (skipped) skipped--;
    else if (depth > 0) depth--;
}

/* F06-4: camera cut counter (PaperBoat FrameInterpolation_DontInterpolateCamera). No reader, as in PaperBoat. */
static unsigned camera_epoch, previous_camera_epoch;
void pm_interp_dont_camera(void) { pm_gpu_kc_cut(); camera_epoch = previous_camera_epoch + 1; }

void pm_interp_drop_keys(void);
void pm_interp_start(void) {
    if (pm_interp_on < 0) pm_interp_on = (pm_debug_has("fps60") || pm_opt.fps60) && !pm_debug_has("nointerp"); /* BTRANS: nointerp = interp off for a test */
    else if (pm_interp_want >= 0 && pm_interp_want != pm_interp_on) {
        /* A new on state starts with empty records and no key frame list, an off state drops both. */
        pm_interp_on = pm_interp_want;
        pm_log("f06: fps60 %d (Options)", pm_interp_on);
        recording = 0;
        pnleaf = pnnode = 0;
        pm_interp_drop_keys();
    }
    pm_interp_want = -1;
    if (!pm_interp_on) return;
    if (!leaves) {
        leaves = malloc(pm_interp_table_bytes());
        if (!leaves) { pm_log_e("f06: no memory for the tables, fps60 off"); pm_interp_on = 0; return; }
        pleaves = leaves + MAX_LEAVES;
        nodes = (Node*)(pleaves + MAX_LEAVES);
        pnodes = nodes + MAX_NODES;
        rtab = (RT*)(pnodes + MAX_NODES);
        repl = (float (*)[4][4])(rtab + RT_SIZE);
        ptab = (short*)(repl + MAX_LEAVES);
        ntab = ptab + PT_SIZE;
        otab = ntab + NT_SIZE;
        nocc = (unsigned short*)(otab + OT_SIZE);
        vmem = (Vtx*)(nocc + MAX_NODES);
        sotab = (SO*)(vmem + VSLOTS * VMAX * 3);
        memset(sotab, 0, SO_N * sizeof(SO));
    }
    nvslot = 0;
    nleaf = 0;
    nnode = 0;
    depth = 0;
    skipped = 0;
    nodes[nnode] = (Node){ hash4(0, 0x67616d65u, 0x6c6f6769u, 0), 0, 0x67616d65u, 0x6c6f6769u, 0 }; /* "game_logic" */
    stack[0] = nnode++;
    memset(otab, 0, OT_SIZE * sizeof(short)); otab[occ_slot(0, 0x67616d65u, 0x6c6f6769u)] = 1; nocc[0] = 0; /* GD1: the root is node 0 */
    recording = 1;
}

/* F06-2: replacement table. Open addressing, keys are the new frame dest pointers. */

const float (*pm_interp_find(const void* m))[4] {
    unsigned h = ((unsigned)m >> 3) * 2654435761u >> (32 - RT_BITS);
    for (int i = 0; i < RT_SIZE; i++, h = (h + 1) & (RT_SIZE - 1)) {
        if (rtab[h].key == m) return repl[rtab[h].idx];
        if (!rtab[h].key) return 0;
    }
    return 0;
}

static unsigned ik_lv, ik_pr, ik_st, ik_rn, ik_rl; /* IK0 */
void pm_interp_ik(unsigned o[5]) { o[0] = ik_lv; o[1] = ik_pr; o[2] = ik_st; o[3] = ik_rn; o[4] = ik_rl; } /* IK0 */
void pm_interp_vtx(const void* cur_, const void* prev_, unsigned n) {
    const Vtx *cur = (const Vtx*)cur_, *prev = (const Vtx*)prev_;
    if (!recording || !vmem || !cur || !prev || n == 0 || n > VMAX) return;
    if (nvslot >= VSLOTS) { vdrop++; return; } /* INTERP7: a vtx past the table is dropped and counted (ivtx log, pm_interp_drops) */
    Vtx* m = vmem + nvslot * 3 * VMAX;
    memcpy(m, cur, n * sizeof(Vtx));
    memcpy(m + VMAX, prev, n * sizeof(Vtx));
    vslot[nvslot].base = cur;
    vslot[nvslot].n = n;
    nvslot++;
}

const void* pm_interp_vfind(const void* v_, unsigned n) {
    const Vtx* v = (const Vtx*)v_;
    if (!vlerped) return v_;
#ifdef VSLOT_FAULT /* host seed only: the walker reads the live table (the race of INTERP7) */
    for (int s = 0; s < nvslot; s++) {
        const Vtx* b = vslot[s].base;
        if (v >= b && n <= vslot[s].n && (unsigned)(v - b) <= vslot[s].n - n) { vsubst++; return vmem + s * 3 * VMAX + 2 * VMAX + (v - b); }
    }
    return v_;
#endif
    for (int s = 0; s < nvslot_w; s++) { /* INTERP7: the copy made by vtx_lerp, never the live table */
        const Vtx* b = vslot_w[s].base;
        if (v >= b && n <= vslot_w[s].n && (unsigned)(v - b) <= vslot_w[s].n - n) { vsubst++; return vmem + s * 3 * VMAX + 2 * VMAX + (v - b); }
    }
    return v_;
}

unsigned pm_interp_drops(void) { return vdrop; } /* INTERP7: vtx dropped for a full table, all records */

static void vtx_lerp(float t) {
    vlerped = 0;
    if (!vmem) return;
    for (int s = 0; s < nvslot; s++) {
        Vtx* c = vmem + s * 3 * VMAX;
        const Vtx* p = c + VMAX;
        Vtx* o = c + 2 * VMAX;
        for (unsigned i = 0; i < vslot[s].n; i++) {
            o[i] = c[i];
            for (int k = 0; k < 3; k++) o[i].v.ob[k] = (s16)(p[i].v.ob[k] + (c[i].v.ob[k] - p[i].v.ob[k]) * t);
        }
    }
    memcpy(vslot_w, vslot, sizeof vslot); nvslot_w = nvslot; /* INTERP7: the walker copy of this step */
    vlerped = nvslot > 0;
    if (nvslot && vlog++ % 60 == 1) pm_log("ivtx f%u slots %d subst %u drop %u", frames, nvslot, vsubst, vdrop);
}

/* INTERP10: texture scroll. A producer records its scroll value (s, t) with the rectangle it draws (pm_scroll_rec, PM_ARECT_S). The t = 0.5
 * pass shifts the texture s, t of that rectangle by -(1 - t) times the step change, the short way round the wrap period (ws, wt). The key
 * pass (repl 0) keeps the value of step N. Records (core 1) and the shifts (pm_interp_lerp, read by the walker) are kept apart. */
#define SC_N 32
typedef struct { const void* key; unsigned idx, gen; int cur[2], prev[2], w[2]; } ScRec;
static ScRec screc[SC_N];
static unsigned nscrec, scover;
static int scsh[SC_N][2];
static int scwrap(int d, int w) {
    const int h = w >> 1;
#ifdef SCROLL_FAULT /* seeded fault for interp10.sh: no short way round the wrap */
    (void)h; return d;
#endif
    if (w <= 0) return d;
    while (d > h) d -= w;
    while (d < -h) d += w;
    return d;
}
unsigned pm_scroll_rec(const void* key, unsigned idx, int s, int t, int ws, int wt) {
    unsigned i;
    ScRec* e;
    if (!recording) return 0u;
    for (i = 0; i < nscrec; i++)
        if (screc[i].key == key && screc[i].idx == idx) break;
    if (i == nscrec) {
        if (nscrec >= SC_N) { scover++; return 0u; }
        screc[i] = (ScRec){ key, idx, ~0u, { 0, 0 }, { 0, 0 }, { 0, 0 } }; /* no step yet */
        nscrec++;
    }
    e = &screc[i];
    if (e->gen != frames + 1u) { /* the first record of this step: the previous step's value is the old one */
        e->prev[0] = e->gen == frames ? e->cur[0] : s;
        e->prev[1] = e->gen == frames ? e->cur[1] : t;
    }
    e->cur[0] = s; e->cur[1] = t; e->w[0] = ws; e->w[1] = wt; e->gen = frames + 1u;
    return i + 1u;
}

/* The shift of a scroll rectangle in the t = 0.5 pass, from pm_interp_lerp. slot is pm_scroll_rec + 0 of the rectangle (0: none). */
int pm_scroll_shift(unsigned slot, int* ds, int* dt) {
    *ds = *dt = 0;
    if (!slot || slot > nscrec) return 0;
    *ds = scsh[slot - 1][0];
    *dt = scsh[slot - 1][1];
    return *ds != 0 || *dt != 0;
}

static int scroll_round(float t, int d) {
    const float x = -(1.f - t) * (float)d;
    return (int)(x < 0.f ? x - 0.5f : x + 0.5f);
}

#ifdef INTERP8_FAULT /* seeded fault for interp8.sh: the (node, idx) key */
#define I8_KEY(lf) hash4((lf)->node, (lf)->idx, 0, 0)
#define I8_SAME(o, l) ((o)->node != (l)->node || (o)->idx != (l)->idx)
#else
#define I8_KEY(lf) hash4((lf)->node, (lf)->site, (lf)->socc, 1u)
#define I8_SAME(o, l) ((o)->node != (l)->node || (o)->site != (l)->site || (o)->socc != (l)->socc)
#endif

/* FLKRX: the occurrences of (node, site) recorded in the step that owns sotab (gen == frames + 1). The probe order is pm_interp_record's. */
static unsigned site_cnt(unsigned node, unsigned site) {
    unsigned h = (node ^ (site * 2246822519u)) >> (32 - RT_BITS);
    for (int k = 0; k < SO_N; k++, h = (h + 1u) & (SO_N - 1u)) {
        const SO* e = &sotab[h];
        if (e->gen != frames + 1u) return 0u;
        if (e->node == node && e->site == site) return e->n;
    }
    return 0u;
}

void pm_interp_lerp(float t) {
    int paired = 0;
    memset(rtab, 0, RT_SIZE * sizeof(RT));
    vtx_lerp(t);
    for (unsigned i = 0; i < nscrec; i++) { /* INTERP10: a scroll rectangle recorded in the last step moves by its change, else 0 */
        const ScRec* e = &screc[i];
        scsh[i][0] = scsh[i][1] = 0;
        if (e->gen != frames + 1u) continue; /* recorded in this step: the lerp runs before pm_interp_stop */
        scsh[i][0] = scroll_round(t, scwrap(e->cur[0] - e->prev[0], e->w[0]));
        scsh[i][1] = scroll_round(t, scwrap(e->cur[1] - e->prev[1], e->w[1]));
    }
    if (!recording || !pnleaf) return;
    for (int i = 0; i < nleaf; i++) leaves[i].cnt = site_cnt(leaves[i].node, leaves[i].site);
    memset(ptab, 0, PT_SIZE * sizeof(short));
#ifdef INTERP8_FAULT
    memset(ntab, 0, NT_SIZE * sizeof(short));
    for (int i = 0; i < pnnode; i++) {
        unsigned h = pnodes[i].id & (NT_SIZE - 1);
        while (ntab[h]) h = (h + 1) & (NT_SIZE - 1);
        ntab[h] = (short)(i + 1);
    }
#endif
    for (int i = 0; i < pnleaf; i++) {
        unsigned h = I8_KEY(&pleaves[i]) & (PT_SIZE - 1);
        while (ptab[h]) h = (h + 1) & (PT_SIZE - 1);
        ptab[h] = (short)(i + 1);
    }
    for (int i = 0; i < nleaf; i++) {
        Leaf* l = &leaves[i];
        int j;
        unsigned h;
#ifdef INTERP8_FAULT
        int ok = 0;
        h = l->node & (NT_SIZE - 1);
        for (; ntab[h]; h = (h + 1) & (NT_SIZE - 1))
            if (pnodes[ntab[h] - 1].id == l->node) { ok = pnodes[ntab[h] - 1].nleaves == nodes[l->ni].nleaves; break; }
        if (!ok) { ik_rn++; continue; } /* IK0 */
#endif
        int hit = 0; /* IK0 */
        h = I8_KEY(l) & (PT_SIZE - 1);
        for (; ptab[h]; h = (h + 1) & (PT_SIZE - 1)) {
            Leaf* o = &pleaves[ptab[h] - 1];
            if (I8_SAME(o, l)) continue;
            if (o->cnt != l->cnt) break; /* FLKRX: the site has another count than the step before (a draw died or spawned): no pair */
            hit = 1; if (!memcmp(o->mf, l->mf, sizeof o->mf)) ik_st++; /* IK0 */
            float (*r)[4] = repl[paired];
            for (j = 0; j < 16; j++) r[j >> 2][j & 3] = (1.f - t) * o->mf[j >> 2][j & 3] + t * l->mf[j >> 2][j & 3];
            unsigned k = ((unsigned)l->dest >> 3) * 2654435761u >> (32 - RT_BITS);
            while (rtab[k].key && rtab[k].key != l->dest) k = (k + 1) & (RT_SIZE - 1);
            if (!rtab[k].key) paired++; /* a dest written twice keeps one slot, the later leaf wins */
            else { memcpy(repl[rtab[k].idx], r, sizeof(repl[0])); break; }
            rtab[k].key = l->dest;
            rtab[k].idx = paired - 1;
            break;
        }
        if (!hit) ik_rl++; /* IK0 */
    }
    pair_leaves += paired;
    ik_lv += nleaf; ik_pr += paired; /* IK0 */
    pair_total += nleaf;
}

void pm_interp_stop(void) {
    previous_camera_epoch = camera_epoch;
    if (!recording) return;
    recording = 0;
    for (int i = 0; i < nleaf; i++) leaves[i].cnt = site_cnt(leaves[i].node, leaves[i].site); /* FLKRX: the counts of this step, for the next pairing */
    memcpy(pleaves, leaves, nleaf * sizeof(Leaf));
    memcpy(pnodes, nodes, nnode * sizeof(Node));
    pnleaf = nleaf;
    pnnode = nnode;
    tot_leaves += nleaf;
    tot_nodes += nnode;
    if ((unsigned)nleaf > peak) peak = nleaf;
    if ((unsigned)nnode > peak_nodes) peak_nodes = nnode;
    if (++frames % 600 == 0) {
        pm_log_d("f06 rec leaves=%u nodes=%u peak=%u (table %d) peak_nodes=%u (table %d) over leaves=%u nodes=%u", tot_leaves / 600, tot_nodes / 600, peak, MAX_LEAVES, peak_nodes, MAX_NODES, over_leaves, over_nodes);
        pm_log_d("f06 skip=%u", nskip); nskip = 0;
        pm_log_d("f06 pair=%u", pair_total ? pair_leaves * 100 / pair_total : 0); /* percent of leaves with an old pair */
        if (over_nodes || over_leaves) pm_log_w("f06 OVER nodes=%u leaves=%u (tables %d %d): the overflow loses its pairs", over_nodes, over_leaves, MAX_NODES, MAX_LEAVES); /* FLKRX8b */
        tot_leaves = tot_nodes = pair_leaves = pair_total = 0;
    }
}

void pm_interp_record(float mf[4][4], void* m) {
    if (!recording) return;
    if (nleaf >= MAX_LEAVES) { over_leaves++; return; }
    Node* n = &nodes[stack[depth]];
    Leaf* l = &leaves[nleaf++];
    l->node = n->id;
    l->ni = stack[depth];
    l->idx = n->nleaves++;
    const unsigned s_ = pm_interp_site; pm_interp_site = 0u;
    unsigned h_ = (n->id ^ (s_ * 2246822519u)) >> (32 - RT_BITS);
    for (;; h_ = (h_ + 1u) & (SO_N - 1u)) {
        SO* e = &sotab[h_];
        if (e->gen != frames + 1u) { *e = (SO){ n->id, s_, frames + 1u, 1u }; l->socc = 0u; break; }
        if (e->node == n->id && e->site == s_) { l->socc = e->n++; break; }
    }
    l->site = s_;
    l->dest = (Mtx*)m;
    memcpy(l->mf, mf, sizeof(l->mf));
}

/* IMOV1: dst = *src for an Mtx that the walker loads. The copy records a leaf for dst with the unpacked src. */
void pm_interp_copy(void* dst, const void* src) {
    memcpy(dst, src, sizeof(Mtx));
    if (!recording) return;
    const u32* w = (const u32*)src;
    float mf[4][4];
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            const int i = r * 2 + (c >> 1); const unsigned sh = (c & 1) ? 0u : 16u;
            const s16 ip = (s16)((w[i] >> sh) & 0xffffu); const u16 fp = (u16)((w[i + 8] >> sh) & 0xffffu);
            mf[r][c] = (float)(s32)(((u32)(s32)ip << 16) | fp) * (1.f / 65536.f);
        }
    pm_interp_record(mf, dst);
}

/* FLKRX8: the key of an image draw: the call key with the image size and format. The raster pointer is not in it: an owner reload moves the pointer. */
unsigned pm_img_key(unsigned call, unsigned w, unsigned h, unsigned fmt, unsigned siz, unsigned raster) { return hash4(call, (w << 16) ^ h, fmt ^ (siz << 8), raster); } /* FLK9: raster is 0 for an owner-keyed image (the reload keeps the key), else the raster pointer */
unsigned pm_interp_node_id(int i) { return (i >= 0 && i < nnode) ? nodes[i].id : 0u; } /* GD1: iocc host test */
int pm_interp_node_n(void) { return nnode; }
