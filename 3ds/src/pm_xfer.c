/* MAPX-1: the transition line. One `xfer` line per door (room change, same map) or map change, printed with pm_log_prof_line (prof mode
 * and logging at warn or more). A map change starts at set_game_mode(GAME_MODE_CHANGE_MAP) (the fade out) and ends 30 steps after the
 * first step that draws the new map (GLOBAL_OVERRIDES_DISABLE_DRAW_FRAME clear after the load). A door starts when its room state leaves
 * idle (rooms.c SetDoorState) and ends 30 steps after it is idle again.
 *   xfer <door|map> <from>-><to> f<steps> max <ms> o34 <n> | fade <ms> load <ms> rom <n>/<KB> yay0 <n>/<KB>/<ms> inv <n> au <ms> init <ms> pre <n>
 *   xfer2 <door|map> n<seq> | dlc <n>/<ms> mdl <miss>/<clr> ent <n> tex <n>/<KB>/<ms> warm <covered frames>/<skipped misses>
 *   xfer3 battle wmax <ms> wo34 <n> song <ms> bks <n>/<ms> dec <n>/<ms>/<maxms> dr <n>/<ms> capcpu <n> pdec <built>/<in>/<drop>
 * A battle entry (kind battle, <map>->btl:<id>) starts at the battle song push and ends 30 steps after the first drawn battle step; its
 * load is load_battle_section. wmax, wo34: the steps before the load (the star wipe). song: snd_song_load. bks: instrument bank loads.
 * dec: VADPCM decodes (render thread), sum and longest. dr: walk drains that waited. capcpu: CPU reads of the colour buffer. pdec: samples
 * pre-decoded on core 1 (pm_prefetch_song): built, put in the cache, dropped.
 * max: the longest step (work ticks, all steps). o34: steps over 34 ms, the load step not counted. fade: the longest step that is neither
 * the load step nor the first drawn step. load: the load_map_by_IDs call. init: the first drawn step of the new map. The stage counters
 * are in pm_xf (pm_port.h); the stage sites read a tick only while a transition is open. Cold code: once per step one load and a branch. */
#include "common.h"
#include "game_modes.h"
#include "map.h"
#include "model.h"
#include "pm_port.h"
#include <stdio.h>
#include <string.h>
unsigned pm_frame_count(void);

PmXf pm_xf;
unsigned pm_hp_a, pm_hp_f; extern unsigned pm_wq_drw; /* MTX0 */
unsigned nd_mc_clears(void); /* nd_model.c */
unsigned nd_mc_reps(void); /* nd_model.c, MAPX-2 */
unsigned nd_mc_trims(void); /* nd_model.c, MAPX-2 */
void nd_mc_fill(unsigned* ent, unsigned* pool); /* nd_model.c, DOORHITCH */
void pm_log_prof_line(const char* fmt, ...); /* pm_log.c */

enum { XF_NONE, XF_DOOR, XF_MAP, XF_BTL, XF_BTX };
static const char* const xf_kname[] = { "none", "door", "map", "battle", "bexit" };
void pm_dspa_dec_mark(unsigned* n, unsigned* us);                /* pm_dspaud.c, BTLWIPE */
void pm_dspa_dec_read(unsigned* n, unsigned* us, unsigned* max); /* pm_dspaud.c, BTLWIPE */
void pm_dspa_pre_read(unsigned* built, unsigned* in, unsigned* drop); /* pm_dspaud.c, BTLWIPE F4 */
#define XF_TAIL 30u      /* steps after the end event */
#define XF_LIMIT 1800u   /* a transition that never ends prints after this many steps */
#define T34 9115808u     /* 34 ms in ticks */
static int xf_kind, xf_loaded, xf_drawn;
static unsigned xf_seq; /* transitions printed since boot (the n field) */
static unsigned xf_steps, xf_tail, xf_max, xf_fade, xf_o34, xf_init, xf_clr0, xf_rep0, xf_trim0;
static unsigned xf_wmax, xf_wo34, xf_dec_n0, xf_dec_us0, xf_pre0[3]; /* BTLWIPE: the steps before the load (the star wipe): longest, over 34 ms; decode counts at the start */
static char xf_from[24], xf_to[24];
/* DOORHITCH: the stage counts of the longest step (xfer3 maxstep): model misses, refused hits, texture and dlc ticks, ROM reads, prof sample.
 * xs_p: the counters at the end of the step before; xs_m: the deltas of the longest step. ehi, phi: the most live cache entries and pool draws at a step end. */
typedef struct { unsigned mdl, rng, tex_t, dlc_t, rom, smp; } XfSnap;
static XfSnap xs_p, xs_m;
static unsigned xs_ehi, xs_phi;
#define XF_BTX_STEPS 240u
extern s32 ItemEntitiesCreated; /* item_entity.c */
static unsigned short xb_tn[XF_BTX_STEPS], xb_tt[XF_BTX_STEPS], xb_dn[XF_BTX_STEPS], xb_dt[XF_BTX_STEPS], xb_rn[XF_BTX_STEPS]; /* BTLLAG: per step deltas: texture misses and tenths of ms, list compiles and tenths, ROM reads */
static unsigned xb_p[5]; /* the counters at the end of the step before */
static unsigned xb_w[XF_BTX_STEPS], xb_spd_step, xb_ie0, xb_ie_n; /* BTLLAG: step ms in tenths, the step of the first spawn_drops, item entities made by it */
static int xf_last_area = -1, xf_last_map = -1; /* the map loaded last: the from of the next map change */

static void map_name(char* o, unsigned n, int a, int m) {
    if (a >= 0 && a < (int)ARRAY_COUNT(gAreas) && m >= 0 && m < gAreas[a].mapCount) snprintf(o, n, "%s", gAreas[a].maps[m].id);
    else snprintf(o, n, "%d:%d", a, m);
}
/* ticks to "ms.tenth" (t / 26811.2; cold, once per printed field). The log slot takes 16 argument words and 160 bytes of %s text, so the line is two
 * lines (xfer, xfer2) and each ms value is a short string. */
static const char* msf(char* o, unsigned t) {
    unsigned v = (unsigned)((unsigned long long)t * 10u / 268112u);
    snprintf(o, 12, "%u.%u", v / 10u, v % 10u);
    return o;
}

/* MTX0: census of the longest steps (xfer5, xfer6), the phase counts (xfer4), the drain callers (xfer7). A step ends in phase o (fade out),
 * c (covered), n (fade in) or t (tail). xr_top: the 10 longest steps, sorted by w. xr_p: the counters at the end of the step before. */
enum { XV_DRN, XV_DRW, XV_DRT, XV_AU, XV_DCN, XV_DCU, XV_RST, XV_ROM, XV_ROMB, XV_YAY, XV_TEX, XV_MDL, XV_DLC, XV_HPA, XV_HPF, XV_LGT, XV_LGN, XV_LGW, XV_PRW, XV_KS, XV_KW, XV_SPD, XV_N }; /* MTX6: logic busy ticks and steps, game wait for the logic, present gate wait, key copies shown, key walks */
typedef struct { unsigned s, w, v[XV_N]; char ph; } XfRow;
static XfRow xr_top[10], xr_p;
static unsigned xr_n, xp_n[4], xp_max[4], xp_o34[4];
void pm_lg_times(unsigned* lg_t, unsigned* lg_n, unsigned* wait_t); /* MTX6: pm_logic.c */
static void xr_snap(XfRow* c) { unsigned n, us, mx; pm_dspa_dec_read(&n, &us, &mx);
    unsigned lt_, ln_, lw_; pm_lg_times(&lt_, &ln_, &lw_); /* MTX6 */
    extern volatile unsigned pm_pres_g[3]; extern unsigned pm_kc_n[2]; /* MTX6: pm_gpu.c PRES1, pm_nusys.c INTERPB3 */
    const unsigned v[XV_N] = { pm_xf.dr_n, pm_wq_drw, pm_xf.dr_t, pm_xf.au_t, n, us, pm_xf.rst_b, pm_xf.rom_n, pm_xf.rom_b, pm_xf.yay_n, pm_xf.tex_n, pm_xf.mdl_miss, pm_xf.dlc_n, pm_hp_a, pm_hp_f,
        lt_, ln_, lw_, pm_pres_g[1], pm_kc_n[0], pm_kc_n[1], pm_xf.spd_t };
    memcpy(c->v, v, sizeof v); }
static void xr_step(unsigned w, int ld) { /* MTX0: the phase and the deltas of one step, the 10 longest steps */
    u8 t; f32 z; get_screen_overlay_params(SCREEN_LAYER_FRONT, &t, &z);
    const int cov = (t == OVERLAY_SCREEN_COLOR || t == OVERLAY_VIEWPORT_COLOR) && z >= 255.0f;
    const int gm = get_game_mode();
    const int p = xf_kind == XF_BTX ? (cov ? 1 : gm == GAME_MODE_BATTLE ? 0 : gm == GAME_MODE_END_BATTLE ? 2 : 3) : (ld || cov || (gOverrideFlags & GLOBAL_OVERRIDES_DISABLE_DRAW_FRAME)) ? 1 : !xf_loaded ? 0 : gm == GAME_MODE_CHANGE_MAP ? 2 : 3;
    XfRow c, d; xr_snap(&c); for (unsigned k = 0; k < XV_N; k++) d.v[k] = c.v[k] - xr_p.v[k];
    xr_p = c; d.s = xf_steps; d.w = w; d.ph = "ocnt"[p];
    xp_n[p]++; if (w > xp_max[p]) xp_max[p] = w; if (w > T34) xp_o34[p]++;
    unsigned i = xr_n < 10u ? xr_n++ : 10u;
    if (i == 10u) { if (w <= xr_top[9].w) return; i = 9u; }
    while (i > 0u && xr_top[i - 1u].w < w) { xr_top[i] = xr_top[i - 1u]; i--; }
    xr_top[i] = d; }

__attribute__((cold, noinline)) static void xf_print(void) {
    unsigned clr = nd_mc_clears() - xf_clr0;
    char m[9][12];
#define XF_L1 "%s->%s f%u max %s o34 %u | fade %s load %s rom %u/%u yay0 %u/%u/%s inv %u au %s init %s pre %u"
#define XF_L2 " | dlc %u/%s mdl %u/%u ent %u tex %u/%u/%s warm %u/%u seam %s dlcp %s entt %s"
    const char* kn = xf_kname[xf_kind];
    pm_log_prof_line(xf_kind == XF_MAP ? "xfer map " XF_L1 : xf_kind == XF_BTL ? "xfer battle " XF_L1 : xf_kind == XF_BTX ? "xfer bexit " XF_L1 : "xfer door " XF_L1, xf_from, xf_to, xf_steps, msf(m[0], xf_max), xf_o34, msf(m[1], xf_fade),
                     msf(m[2], pm_xf.load_t), pm_xf.rom_n, pm_xf.rom_b >> 10, pm_xf.yay_n, pm_xf.yay_b >> 10, msf(m[3], pm_xf.yay_t), pm_xf.inv_n,
                     msf(m[4], pm_xf.au_t), msf(m[5], xf_init), pm_xf.yay_pre);
    pm_log_prof_line("xfer2 %s n%u" XF_L2, kn, ++xf_seq, pm_xf.dlc_n, msf(m[6], pm_xf.dlc_t), pm_xf.mdl_miss, clr,
                     pm_xf.ent_n, pm_xf.tex_n, pm_xf.tex_b >> 10, msf(m[7], pm_xf.tex_t), pm_xf.warm_f, pm_xf.warm_skip,
                     msf(m[0], pm_xf.seam_t), msf(m[1], pm_xf.dlcp_t), msf(m[2], pm_xf.ent_t));
    if (xf_kind == XF_BTL) { /* BTLWIPE: the wipe steps and the audio and drain stages of a battle entry */
        unsigned dn, dus, dmax, pb, pi, pd;
        pm_dspa_dec_read(&dn, &dus, &dmax);
        pm_dspa_pre_read(&pb, &pi, &pd);
        dus -= xf_dec_us0;
        pm_log_prof_line("xfer3 battle wmax %s wo34 %u song %s bks %u/%s dec %u/%u.%u/%u.%u dr %u/%s capcpu %u pdec %u/%u/%u", msf(m[0], xf_wmax), xf_wo34,
                         msf(m[1], pm_xf.song_t), pm_xf.bk_n, msf(m[2], pm_xf.bk_t), dn - xf_dec_n0, dus / 1000u, (dus % 1000u) / 100u, dmax / 1000u,
                         (dmax % 1000u) / 100u, pm_xf.dr_n, msf(m[3], pm_xf.dr_t), pm_xf.cap_cpu,
                         pb - xf_pre0[0], pi - xf_pre0[1], pd - xf_pre0[2]);
    }
    if (pm_xf.diag) { /* MAPX-2 switch xferdiag: the 6 key words that most misses differ in first (92: no stored entry of the model) */
        char b[160]; unsigned n = 0, used[93] = { 0 };
        for (int r = 0; r < 6; r++) {
            unsigned bj = 93u, bc = 0;
            for (unsigned j = 0; j < 93u; j++) if (!used[j] && pm_xf.wh[j] > bc) { bc = pm_xf.wh[j]; bj = j; }
            if (bj == 93u) break;
            used[bj] = 1;
            { extern uint32_t nd_mc_xbits[92]; n += (unsigned)snprintf(b + n, sizeof b - n, " w%u:%u:%x", bj, bc, bj < 92u ? (unsigned)nd_mc_xbits[bj] : 0u); if (bj < 92u) nd_mc_xbits[bj] = 0; }
        }
        b[n] = 0;
        pm_log_prof_line("xferk %s miss %u rep %u trim %u first%s", kn, pm_xf.mdl_miss, nd_mc_reps() - xf_rep0, nd_mc_trims() - xf_trim0, b);
    }
    /* DOORHITCH: the longest step by stage, and the cache fill over the transition (after xferk: the test until-line); a battle entry has its BTLWIPE xfer3 line */
#define XF_L3 " n%u | maxstep mdl %u rng %u tex %s dlc %s rom %u smp %u | rng %u trim %u phi %u ehi %u rdw %s hid %u"
    if (xf_kind != XF_BTL) pm_log_prof_line(xf_kind == XF_MAP ? "xfer3 map" XF_L3 : "xfer3 door n%u | maxstep mdl %u rng %u tex %s dlc %s rom %u smp %u | rng %u trim %u phi %u ehi %u rdw %s hid %u",
                     xf_seq, xs_m.mdl, xs_m.rng, msf(m[6], xs_m.tex_t), msf(m[7], xs_m.dlc_t), xs_m.rom, xs_m.smp, pm_xf.mdl_rng, nd_mc_trims() - xf_trim0, xs_phi, xs_ehi, msf(m[8], pm_xf.rdw_t), pm_xf.hid_d);
    /* MTX0: xfer5 and xfer6 per top step (t is the rank, 0 the longest), xfer4 phase counts, xfer7 drain callers */
    for (unsigned i = 0; i < xr_n; i++) { const XfRow* r = &xr_top[i]; const unsigned* v = r->v;
        pm_log_prof_line("xfer5 %s t%u s%u %c w %s dr %u/%u/%s au %s dec %u/%u rst %u", kn, i, r->s, r->ph, msf(m[0], r->w), v[XV_DRN], v[XV_DRW], msf(m[1], v[XV_DRT]), msf(m[2], v[XV_AU]), v[XV_DCN], v[XV_DCU] / 1000u, v[XV_RST] >> 10);
        pm_log_prof_line("xfer6 %s t%u rom %u/%u yay %u tex %u mdl %u dlc %u hp %u/%u spd %s", kn, i, v[XV_ROM], v[XV_ROMB] >> 10, v[XV_YAY], v[XV_TEX], v[XV_MDL], v[XV_DLC], v[XV_HPA], v[XV_HPF], msf(m[6], v[XV_SPD]));
        pm_log_prof_line("xfer8 %s t%u s%u lg %s/%u gw %s pres %s key %u/%u", kn, i, r->s, msf(m[3], v[XV_LGT]), v[XV_LGN], msf(m[4], v[XV_LGW]), msf(m[5], v[XV_PRW]), v[XV_KS], v[XV_KW]); } /* MTX6: lg = logic thread busy ms/steps, gw = game thread wait for the logic, pres = present gate wait, key = copies shown/key walks */
    pm_log_prof_line("xfer4 %s n%u | o %u/%s/%u c %u/%s/%u n %u/%s/%u t %u/%s/%u pf %u", kn, xf_seq, xp_n[0], msf(m[0], xp_max[0]), xp_o34[0], xp_n[1], msf(m[1], xp_max[1]), xp_o34[1],
                     xp_n[2], msf(m[2], xp_max[2]), xp_o34[2], xp_n[3], msf(m[3], xp_max[3]), xp_o34[3], pm_xf.pff_n); /* MTX2 */
    if (xf_kind == XF_BTX) { /* BTLLAG: the spawn, then every step in tenths of ms, 24 per line */
        pm_log_prof_line("xfer9 bexit spawn_drops %u calls %s ms, %u item entities, first at step %u", pm_xf.spd_n, msf(m[0], pm_xf.spd_t), xb_ie_n, xb_spd_step);
        for (unsigned i = 0; i < XF_BTX_STEPS && i < xf_steps; i += 24u) {
            char b[160]; unsigned n = 0;
            for (unsigned j = i; j < i + 24u && j < XF_BTX_STEPS && j < xf_steps; j++) n += (unsigned)snprintf(b + n, sizeof b - n, " %u", xb_w[j]);
            pm_log_prof_line("xfer10 bexit s%u%s", i + 1u, b);
        }
        for (unsigned i = 0, k = 0; i < XF_BTX_STEPS && i < xf_steps && k < 40u; i++) /* the steps with a texture or list build over 0.3 ms, or a ROM read */
            if (xb_tt[i] > 3u || xb_dt[i] > 3u || xb_rn[i]) { k++; pm_log_prof_line("xfer11 bexit s%u w %u tex %u/%u dlc %u/%u rom %u", i + 1u, xb_w[i], xb_tn[i], xb_tt[i], xb_dn[i], xb_dt[i], xb_rn[i]); }
    }
    pm_log_prof_line("xfer7 %s n%u drc %08x %u %s %08x %u %s %08x %u %s %08x %u %s", kn, xf_seq, (unsigned)(size_t)pm_xf.dc[0].k, pm_xf.dc[0].n, msf(m[0], pm_xf.dc[0].t),
                     (unsigned)(size_t)pm_xf.dc[1].k, pm_xf.dc[1].n, msf(m[1], pm_xf.dc[1].t), (unsigned)(size_t)pm_xf.dc[2].k, pm_xf.dc[2].n, msf(m[2], pm_xf.dc[2].t),
                     (unsigned)(size_t)pm_xf.dc[3].k, pm_xf.dc[3].n, msf(m[3], pm_xf.dc[3].t));
    xf_kind = XF_NONE;
    pm_xf.on = 0;
}
__attribute__((cold, noinline)) static void xf_begin(int kind) {
    if (xf_kind != XF_NONE) xf_print(); /* a door still in its tail: print it first */
    memset(&pm_xf, 0, sizeof pm_xf);
    pm_xf.on = 1;
    pm_xf.diag = pm_debug_has("xferdiag");
    xf_kind = kind;
    xf_loaded = xf_drawn = 0;
    xf_steps = xf_tail = xf_max = xf_fade = xf_o34 = xf_init = xf_wmax = xf_wo34 = 0;
    pm_dspa_dec_mark(&xf_dec_n0, &xf_dec_us0);
    pm_dspa_pre_read(&xf_pre0[0], &xf_pre0[1], &xf_pre0[2]);
    xf_clr0 = nd_mc_clears(); xf_rep0 = nd_mc_reps(); xf_trim0 = nd_mc_trims();
    memset(&xs_p, 0, sizeof xs_p); memset(&xs_m, 0, sizeof xs_m); xs_ehi = xs_phi = 0;
    memset(xr_top, 0, sizeof xr_top); xr_n = 0; memset(xp_n, 0, sizeof xp_n); memset(xp_max, 0, sizeof xp_max); memset(xp_o34, 0, sizeof xp_o34); xr_snap(&xr_p); /* MTX0 */
}
void pm_xfer_map_begin(void) {
    xf_begin(XF_MAP);
    map_name(xf_from, sizeof xf_from, xf_last_area, xf_last_map);
    snprintf(xf_to, sizeof xf_to, "?");
}
static int xh_on; /* DOORHITCH step 3: armed by a map load (2 in the load step, then 1 until a scan finds no new hidden model) */
void pm_xfer_map_load(int area, int map) {
    xf_last_area = area; xf_last_map = map;
    xh_on = 2; /* 2: the load step itself (the map scripts have not hidden the room models yet) */
    if (xf_kind != XF_MAP) return; /* a load outside a map change (enter world, a battle return): no line */
    map_name(xf_to, sizeof xf_to, area, map);
    pm_xf.load_step = 1;
    xf_loaded = 1;
}
/* BTLWIPE: a battle entry. Starts at the battle song push of PRE_BATTLE_INIT (the star wipe starts there), the load is load_battle_section,
 * and it ends 30 steps after the first step that draws the battle. */
void pm_xfer_btl_begin(void) {
    xf_begin(XF_BTL);
    map_name(xf_from, sizeof xf_from, gGameStatusPtr->areaID, gGameStatusPtr->mapID);
    snprintf(xf_to, sizeof xf_to, "btl:?");
}
void pm_xfer_btl_load(unsigned ticks) {
    if (xf_kind != XF_BTL) return;
    snprintf(xf_to, sizeof xf_to, "btl:%04x", (unsigned)gCurrentBattleID & 0xFFFFu);
    pm_xf.load_t += ticks;
    pm_xf.load_step = 1;
    xf_loaded = 1;
}
/* BTLLAG: the battle exit. Starts at set_game_mode(END_BATTLE) and ends XF_BTX_STEPS steps later (the fade, the defeat script, the reward spawn, the
 * first world steps). Phase letters of xfer5: o battle mode, c screen covered, n END_BATTLE mode, t world. xfer6 spd: the spawn_drops ticks of the step. */
void pm_xfer_btx_begin(void) {
    xf_begin(XF_BTX);
    map_name(xf_from, sizeof xf_from, gGameStatusPtr->areaID, gGameStatusPtr->mapID);
    snprintf(xf_to, sizeof xf_to, "btl:%04x", (unsigned)gCurrentBattleID & 0xFFFFu);
    xf_tail = XF_BTX_STEPS;
    memset(xb_w, 0, sizeof xb_w); memset(xb_tn, 0, sizeof xb_tn); memset(xb_tt, 0, sizeof xb_tt); memset(xb_dn, 0, sizeof xb_dn); memset(xb_dt, 0, sizeof xb_dt); memset(xb_rn, 0, sizeof xb_rn); memset(xb_p, 0, sizeof xb_p); xb_spd_step = xb_ie_n = 0;
}
unsigned pm_xfer_spd_begin(void) { if (!pm_xf.on) return 0u; xb_ie0 = (unsigned)ItemEntitiesCreated; return pm_ticks() | 1u; }
void pm_xfer_spd_end(unsigned t0) { if (!t0) return; if (!pm_xf.spd_n) xb_spd_step = xf_steps; pm_xf.spd_n++; pm_xf.spd_t += pm_ticks() - (t0 & ~1u); xb_ie_n += (unsigned)ItemEntitiesCreated - xb_ie0; }
void pm_xfer_door(int state) {
    if (state != 0) {
        if (xf_kind == XF_MAP || xf_kind == XF_BTL || xf_kind == XF_BTX) return;
        char m[16];
        map_name(m, sizeof m, gGameStatusPtr->areaID, gGameStatusPtr->mapID);
        xf_begin(XF_DOOR);
        snprintf(xf_from, sizeof xf_from, "%s:%s", m, state == 1 ? "out" : "in");
        snprintf(xf_to, sizeof xf_to, "%s:%s", m, state == 1 ? "in" : "out");
    } else if (xf_kind == XF_DOOR && !xf_tail) xf_tail = XF_TAIL;
}
/* MAPX-3: warm frames. After the map load the first drawn frames lie under the opaque front overlay of the fade (the frame that ends AWAIT_MAIN
 * and the first FADE_IN frame: type screen or viewport colour, progress 255). There the walk builds the model cache with a count budget per frame;
 * a model record miss over the budget draws nothing (it is not seen) and builds in the next frame. The first frame with the overlay below 255 builds
 * the rest. Before, the whole first frame of the new map built every list, model and texture (one long frame); now that work spreads over the
 * covered frames. Deterministic: a count, no time. Called on a miss only. */
#define XF_WARM_MDL 64u /* model record misses built per covered frame */
static unsigned xw_f = ~0u, xw_n; static int xw_cov;
int pm_xfer_skip(int kind) {
    (void)kind;
    if (xf_kind != XF_MAP || !xf_loaded) return 0;
    unsigned f = pm_frame_count();
    if (f != xw_f) {
        u8 t; f32 z;
        xw_f = f; xw_n = 0;
        get_screen_overlay_params(SCREEN_LAYER_FRONT, &t, &z);
        xw_cov = (t == OVERLAY_SCREEN_COLOR || t == OVERLAY_VIEWPORT_COLOR) && z >= 255.0f;
        if (xw_cov) pm_xf.warm_f++;
    }
    if (!xw_cov) return 0;
    if (++xw_n <= XF_WARM_MDL) return 0;
    pm_xf.warm_skip++;
    return 1;
}
void pm_xfer_step(unsigned long long t0, unsigned long long t1) {
    if (xf_kind == XF_NONE) return;
    unsigned w = (unsigned)(t1 - t0);
    int ld = pm_xf.load_step;
    pm_xf.load_step = 0;
    xf_steps++;
    {   /* DOORHITCH: the deltas of this step; the longest step keeps its own */
        XfSnap c = { pm_xf.mdl_miss, pm_xf.mdl_rng, pm_xf.tex_t, pm_xf.dlc_t, pm_xf.rom_n, 0 };
        if (w > xf_max) { xs_m.mdl = c.mdl - xs_p.mdl; xs_m.rng = c.rng - xs_p.rng; xs_m.tex_t = c.tex_t - xs_p.tex_t; xs_m.dlc_t = c.dlc_t - xs_p.dlc_t; xs_m.rom = c.rom - xs_p.rom; xs_m.smp = pm_xf.step_smp != 0; }
        xs_p = c;
        unsigned en, pn; nd_mc_fill(&en, &pn);
        if (en > xs_ehi) xs_ehi = en;
        if (pn > xs_phi) xs_phi = pn;
    }
    if (w > xf_max) xf_max = w;
    if (xf_kind == XF_BTX && xf_steps <= XF_BTX_STEPS) { /* BTLLAG */
        const unsigned k = xf_steps - 1u, c[5] = { pm_xf.tex_n, pm_xf.tex_t, pm_xf.dlc_n, pm_xf.dlc_t, pm_xf.rom_n };
        xb_w[k] = w / 26811u; xb_tn[k] = (unsigned short)(c[0] - xb_p[0]); xb_tt[k] = (unsigned short)((c[1] - xb_p[1]) / 26811u); xb_dn[k] = (unsigned short)(c[2] - xb_p[2]);
        xb_dt[k] = (unsigned short)((c[3] - xb_p[3]) / 26811u); xb_rn[k] = (unsigned short)(c[4] - xb_p[4]);
        for (int q = 0; q < 5; q++) xb_p[q] = c[q];
    }
    int init = 0;
    if (xf_kind == XF_BTL && !xf_loaded && !ld) { /* the star wipe steps */
        if (w > xf_wmax) xf_wmax = w;
        if (w > T34) xf_wo34++;
    }
    if ((xf_kind == XF_MAP || xf_kind == XF_BTL) && xf_loaded && !xf_drawn && !ld && !(gOverrideFlags & GLOBAL_OVERRIDES_DISABLE_DRAW_FRAME)) {
        xf_drawn = 1; init = 1; xf_init = w; xf_tail = XF_TAIL; /* the first step that draws the new map */
    }
    if (!ld && w > T34) xf_o34++;
    if (!ld && !init && w > xf_fade) xf_fade = w;
    xr_step(w, ld); /* MTX0 */
    if ((xf_tail && --xf_tail == 0) || xf_steps >= XF_LIMIT) xf_print();
}
/* DOORHITCH step 3: the first entry of a room. Its models (the house interior on kmr_20) are hidden by the room scripts after the load and first
 * drawn in the door, where their display lists were compiled inside the door steps (kmr_20: 39 lists). After a map load the logic thread posts the
 * list of each hidden model to the walker, which compiles it after the frame's walk (nd_shape.c pm_dlc_prebuild, no walker state): XH_STEP per
 * frame under the covered frames of the load (the overlay at 255, as pm_xfer_skip), then one per drawn frame once the map line has ended and no
 * door is open, until a scan finds no new hidden model. The covered frames alone do not reach the room models: kmr_20 creates its room
 * (CreateMapRoom) in the second covered frame and hides the interior after it. Textures are not loaded here: a load from outside a draw moves the
 * texture unit state the walker draws with (iwa_10 det shots changed), and the kmr_20 interior textures were already cached. Deterministic: a
 * count, no time. */
#define XH_STEP 12u
static uint32_t xh_done[MAX_MODELS / 32]; static unsigned xh_n; /* models posted since the load: by index, the count */
typedef struct { const void* dl; int stat; } XhQ; /* SEAM2: the list and whether its model matrix is static */
static void wq_xh(void* a) { int pm_dlc_prebuild(const void* l, int stat); const XhQ* q = (const XhQ*)a; if (pm_dlc_prebuild(q->dl, q->stat)) pm_xf.hid_d++; } /* walker side */
void pm_xfer_hidden(void) {
    if (!xh_on) return;
    if (xh_on == 2 || (gOverrideFlags & GLOBAL_OVERRIDES_DISABLE_DRAW_FRAME)) { xh_on = 1; memset(xh_done, 0, sizeof xh_done); xh_n = 0; return; }
    u8 t; f32 z;
    get_screen_overlay_params(SCREEN_LAYER_FRONT, &t, &z);
    const int cov = (t == OVERLAY_SCREEN_COLOR || t == OVERLAY_VIEWPORT_COLOR) && z >= 255.0f;
    if (!cov && xf_kind != XF_NONE) return; /* the fade-in of a map change or a door: those frames build their own models */
    const unsigned lim = cov ? XH_STEP : 1u;
    unsigned n = 0;
    for (unsigned i = 0; i < MAX_MODELS && n < lim; i++) {
        Model* m = (*gCurrentModels)[i];
        if (!m || !(m->flags & MODEL_FLAG_HIDDEN) || (m->flags & (MODEL_FLAG_INACTIVE | MODEL_FLAG_HAS_LOCAL_VERTEX_COPY))) continue;
        if (!m->modelNode || !m->modelNode->displayData || (xh_done[i >> 5] & (1u << (i & 31u)))) continue;
        xh_done[i >> 5] |= 1u << (i & 31u);
        XhQ q = { m->modelNode->displayData->displayList, m->finalMtx == &m->savedMtx && !(m->flags & MODEL_FLAG_BILLBOARD) }; /* SEAM2 */
        pm_wq_post_reader(wq_xh, &q, sizeof q); /* MTX1: the prebuild reads the shape lists */
        n++;
    }
    xh_n += n;
    if (!n && !cov) { xh_on = 0; pm_log_d("xfer hidden f%u posted %u", pm_frame_count(), xh_n); }
}
