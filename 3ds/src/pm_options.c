/* F11-1: port settings. options.ini in the working folder (PT30: was options.txt, read as a fallback once) (sdmc:/3ds/PaperMario). One key=value per line. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "pm_port.h"
#include "pm_setup_force.h" /* SETUP6: the Select menu row that sets the first-time setup */
#include "pm_fpsmode.h"
#include "pm_fps_opt.h"
#include "pm_region.h"
#include "pm_escmode.h"
#include "pm_build.h"
#include "pm_clipmode.h" /* CULL7 */
void pm_gpu_clip_changed(void); /* CULL7: pm_gpu.c */

int pm_debug_value(const char* key, char* out, unsigned n);
int pm_debug_mode(const char* key); /* CFG-1, pm_log.c: -1 absent, 0 off, 1 on */

/* Designated initializers: a value cannot move to the next field when a field is added. Defaults: fps60 off, wide off, dbg_hud on, dbg_stats, dbg_nofog, dbg_nolight, o3ds_z off, log on, live, disk and con levels warn, fixedseed off, dpad_mode multi, dz_pad 15, dz_cs 0, rep_delay 500, rep_rate 200, fskip on, hud_ms 1000, pos_hud off, poslog off, esc_mode hbmenu. */
PmOpt pm_opt = {
    .fps60 = 0, .wide = 0, .dbg_hud = 1, .dbg_stats = 0, .dbg_nofog = 0, .dbg_nolight = 0, .o3ds_z = 0,
    .log = 1, .livelevel = 1, .disklevel = 1, .conlevel = 1, .prof_disk = 0, .fixedseed = 0, .dpad_mode = 0,
    .dz_pad = 15, .dz_cs = 0, .rep_delay = 500, .rep_rate = 200, .fskip = 1, .hud_ms = 1000, .pos_hud = 0, .poslog = 0, .esc_mode = PM_ESC_DEFAULT,
    .game_fps = 30, .disp_fps = 60, /* R2d: pm_options_init sets the region default (PAL 25 and 50) */
};
/* Fails the build when PmOpt gains or loses a field without this initializer being updated. */
_Static_assert(sizeof(PmOpt) == 25 * sizeof(int), "PmOpt field count changed: update pm_opt above");
/* ARG1, LOG5: the saved logging values (options.ini, or the defaults). pm_opt holds the values of this run (a launch argument may differ). */
static int sv_log = 1, sv_live = 1, sv_disk = 1, sv_con = 1, sv_prof_disk = 0;
/* PROFROW: the Profiling row. Modes 0 off, 1 prof, 2 phase (the index of prof_name). prof_row is this run, sv_prof the saved value (options.ini profmode=). */
static const char* const prof_name[3] = { "off", "prof", "phase" };
static const char* const prof_label[3] = { "Off", "Prof", "Phase" };
static int prof_row, sv_prof;
static int seed_boot; /* Fixed Seed of this run (pm_os.c:55 reads it once) */
/* CFG-1: where a run value came from, for the boot line (and the panel, CFG-2): F launch word or debug3ds.txt, I options.ini, D default.
 * ini_bits: the keys options.ini gave (1 log, 2 live, 4 disk, 8 con, 16 profmode). prof_src: the source of prof_row. */
static int ini_bits;
static char prof_src = 'D';
static char src_lv[3] = { 'D', 'D', 'D' }; /* CFG-2: live, disk, con level sources (the panel) */
void pm_log_header(char* panel, int np, char* live, int nl); /* pm_log.c */
/* CFG-2: the panel text to the log, at boot and after each menu change of a level or the Profiling row (event line "panel: ..."). */
static void panel_echo(void) {
    char p[40], l[24];
    pm_log_header(p, sizeof p, l, sizeof l);
    pm_log_w("panel: %s %s", p, l);
}
/* CFG-2: the source letters of the panel: out[0..2] live, disk, con; out[3] Profiling. F launch word, I options.ini or menu, D default. */
void pm_options_src(char* out) {
    out[0] = src_lv[0]; out[1] = src_lv[1]; out[2] = src_lv[2]; out[3] = prof_src;
}
int pm_options_prof_row(void) { return prof_row; }
void nd_mc_flush_all(void); /* nd_model.c */
void pm_prof_row_set(int mode); /* pm_phase.c: applies at the next drawn frame end */

/* F11-5: N64 button masks by name, the cycle order of the menu, and the 3DS input names (options.txt keys map.<input>=<button>) */
static const struct { const char* name; unsigned short mask; } n64_btn[] = { {"NONE", 0}, {"A", 0x8000}, {"B", 0x4000}, {"Z", 0x2000}, {"START", 0x1000}, {"L", 0x0020}, {"R", 0x0010},
                                                                              {"CUP", 0x0008}, {"CDOWN", 0x0004}, {"CLEFT", 0x0002}, {"CRIGHT", 0x0001} };
#define N_BTN ((int)(sizeof n64_btn / sizeof n64_btn[0]))
const char* const pm_in_name[PM_NIN] = { "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "START", "DUP", "DDOWN", "DLEFT", "DRIGHT", "CSUP", "CSDOWN", "CSLEFT", "CSRIGHT" };
static const unsigned short map_def[PM_NIN] = { 0x8000, 0x4000, 0x0008, 0x0004, 0x2000, 0x2000, 0x0020, 0x0010, 0x1000, 0x0008, 0x0004, 0x0002, 0x0001, 0x0008, 0x0004, 0x0002, 0x0001 };
unsigned short pm_map[PM_NIN] = { 0x8000, 0x4000, 0x0008, 0x0004, 0x2000, 0x2000, 0x0020, 0x0010, 0x1000, 0x0008, 0x0004, 0x0002, 0x0001, 0x0008, 0x0004, 0x0002, 0x0001 };
const char* pm_n64_name(unsigned short mask) {
    for (int i = 0; i < N_BTN; i++) if (n64_btn[i].mask == mask) return n64_btn[i].name;
    return "?";
}
unsigned short pm_n64_next(unsigned short mask) {
    for (int i = 0; i < N_BTN; i++) if (n64_btn[i].mask == mask) return n64_btn[(i + 1) % N_BTN].mask;
    return n64_btn[0].mask;
}
/* PT60: one hold repeat for the Options panel and the Select menu, for the D-pad and the circle pad. The first step fires at once, the second after
 * rep_delay ms (500 = 15 game updates), the next ones every rep_rate ms (200 = 6 updates, the F11-9 gap of the panel). */
int pm_repeat(PmRepeat* r, int dir, int tps) {
    int delay = pm_opt.rep_delay * tps / 1000, rate = pm_opt.rep_rate * tps / 1000;
    if (dir == 0) { r->dir = 0; r->t = 0; r->n = 0; return 0; }
    if (dir != r->dir) { r->dir = dir; r->t = 0; r->n = 1; return 1; }
    if (++r->t >= (r->n == 1 ? delay : rate)) { r->t = 0; r->n++; return 1; }
    return 0;
}
/* UI1c: D-pad mode. One setting, two views (the Controls tab and the Select menu). The O3DS has no analog choice. */
static const char* const dpad_name[3] = { "multi", "cstick", "analog" };
static const char* const dpad_label[3] = { "Multifunction", "To C-Stick", "To Analog" };
static int dpad_eff(void) { return pm_opt.dpad_mode == 2 && !pm_new3ds ? 0 : pm_opt.dpad_mode; }
const char* pm_dpad_mode_name(void) { return dpad_label[dpad_eff()]; }
/* ESCAPE2: START+SELECT mode. 0 Homebrew Menu, 1 Quit (close the game to the HOME Menu), 2 HOME Menu (suspend), 3 Restart game (dev builds: pm_escmode.h). */
static const char* const esc_name[4] = { "hbmenu", "quit", "home", "restart" };
static const char* const esc_label[4] = { "Homebrew Menu", "Quit", "HOME Menu", "Restart game" };
const char* pm_esc_name(int m) { return esc_name[m < 0 || m >= PM_ESC_COUNT ? 0 : m]; }
void pm_dpad_mode_next(void) {
    pm_opt.dpad_mode = (dpad_eff() + 1) % (pm_new3ds ? 3 : 2);
    pm_options_touch();
    pm_log("options: dpad_mode %s", dpad_name[pm_opt.dpad_mode]);
}
void pm_map_reset(void) { memcpy(pm_map, map_def, sizeof pm_map); }

static int* opt_field(const char* key) {
    if (!strcmp(key, "fps60")) return &pm_opt.fps60;
    if (!strcmp(key, "wide")) return &pm_opt.wide;
    if (!strcmp(key, "hud")) return &pm_opt.dbg_hud;
    if (!strcmp(key, "stats")) return &pm_opt.dbg_stats;
    if (!strcmp(key, "nofog")) return &pm_opt.dbg_nofog;
    if (!strcmp(key, "nolight")) return &pm_opt.dbg_nolight;
    if (!strcmp(key, "o3dsz")) return &pm_opt.o3ds_z;
    if (!strcmp(key, "fixedseed")) return &pm_opt.fixedseed;
    if (!strcmp(key, "fskip")) return &pm_opt.fskip;
    if (!strcmp(key, "poshud")) return &pm_opt.pos_hud;
    if (!strcmp(key, "poslog")) return &pm_opt.poslog; /* MN7 rest */
    return NULL;
}

void pm_options_write(void) {
    FILE* f = fopen("options.tmp", "w");
    /* PT30: INI file, key=value lines. The Warp-to choice is not saved (PT01b): a boot-time warp is only for the debug switches. */
    if (!f) {
        pm_log_e("options: cannot write options.tmp");
        return;
    }
    fprintf(f, "; Paper Mario 3DS port settings (key=value)\nversion=2\nfps60=%d\nwide=%d\nhud=%d\nstats=%d\nnofog=%d\nnolight=%d\no3dsz=%d\nlog_on=%d\nlive_level=%d\ndisk_level=%d\ncon_level=%d\nprof_disk=%d\nfixedseed=%d\ndpad_mode=%s\ndz_pad=%d\ndz_cs=%d\nrep_delay=%d\nrep_rate=%d\nfskip=%d\nhudint=%d\nposhud=%d\nposlog=%d\nescmode=%s\nprofmode=%s\ngame_fps=%d\ndisp_fps=%d\n",pm_opt.fps60, pm_opt.wide, pm_opt.dbg_hud,
            pm_opt.dbg_stats, pm_opt.dbg_nofog, pm_opt.dbg_nolight, pm_opt.o3ds_z, sv_log, sv_live, sv_disk, sv_con, sv_prof_disk, pm_opt.fixedseed, dpad_name[pm_opt.dpad_mode], pm_opt.dz_pad, pm_opt.dz_cs, pm_opt.rep_delay, pm_opt.rep_rate, pm_opt.fskip, pm_opt.hud_ms, pm_opt.pos_hud, pm_opt.poslog, esc_name[pm_opt.esc_mode], prof_name[sv_prof], pm_opt.game_fps, pm_opt.disp_fps);
    for (int i = 0; i < PM_NIN; i++) if (pm_map[i] != map_def[i]) fprintf(f, "map.%s=%s\n", pm_in_name[i], pm_n64_name(pm_map[i]));
    if (fclose(f) != 0) {
        pm_log_e("options: write of options.tmp failed");
        return;
    }
    if (rename("options.tmp", "options.ini") != 0) { unlink("options.ini"); if (rename("options.tmp", "options.ini") != 0) pm_log_e("options: rename to options.ini failed"); } /* SAVEFIX: the old file stays until the new one is complete */
}

void pm_options_init(void) {
    char line[64];
    int have = 0;
    pm_opt.game_fps = pm_game_fps_default(pm_fps_region_pal(PM_REGION_STR)); /* R2d: the region speed, a key below overrides it */
    pm_opt.disp_fps = pm_disp_fps_default(pm_fps_region_pal(PM_REGION_STR));
    FILE* f = fopen("options.ini", "r"); if (!f && (f = fopen("options.tmp", "r")) != NULL) pm_log_w("options: options.ini missing, read options.tmp (a cut write)"); /* SAVEFIX */
    int from_txt = 0;
    if (!f && (f = fopen("options.txt", "r")) != NULL) from_txt = 1; /* PT30: old name, read once, options.ini is written below */
    int ver = 0, migrated = 0, v1set[3] = { 0, 0, 0 }, v1val[3] = { 0, 0, 0 }; /* LOG5: version 1 keys log, loglevel, conlevel are read here and migrated after the loop */
    if (f) {
        have = 1;
        while (fgets(line, sizeof(line), f)) {
            char* eq = strchr(line, '=');
            char* end;
            long v;
            int* fld;
            line[strcspn(line, "\r\n")] = 0;
            if (!line[0] || line[0] == ';' || line[0] == '#' || line[0] == '[') continue; /* PT30: INI comment and section lines */
            if (!eq) {
                pm_log_w("options: skip line '%s'", line);
                continue;
            }
            *eq = 0;
            if (!strcmp(line, "version")) { ver = atoi(eq + 1); continue; }
            if (!strcmp(line, "log_on") || !strcmp(line, "live_level") || !strcmp(line, "disk_level") || !strcmp(line, "con_level")) { /* LOG5: version 2 keys, -1 off or 0..3 (log_on 0 or 1) */
                int* tf = !strcmp(line, "log_on") ? &pm_opt.log : !strcmp(line, "live_level") ? &pm_opt.livelevel : !strcmp(line, "disk_level") ? &pm_opt.disklevel : &pm_opt.conlevel;
                int hi = tf == &pm_opt.log ? 1 : 3;
                v = strtol(eq + 1, &end, 10);
                if (end == eq + 1 || *end || v < (tf == &pm_opt.log ? 0 : -1) || v > hi) pm_log_w("options: skip key '%s' value '%s'", line, eq + 1);
                else { *tf = (int)v; ini_bits |= tf == &pm_opt.log ? 1 : tf == &pm_opt.livelevel ? 2 : tf == &pm_opt.disklevel ? 4 : 8; }
                continue;
            }
            if (!strcmp(line, "prof_disk")) { /* U2: 0 or 1, profiling lines also to log.txt */
                v = strtol(eq + 1, &end, 10);
                if (end == eq + 1 || *end || v < 0 || v > 1) pm_log_w("options: skip key '%s' value '%s'", line, eq + 1);
                else pm_opt.prof_disk = (int)v;
                continue;
            }
            if (!strcmp(line, "log") || !strcmp(line, "loglevel") || !strcmp(line, "conlevel")) { /* LOG5: version 1 keys, migrated after the loop */
                int k = !strcmp(line, "log") ? 0 : !strcmp(line, "loglevel") ? 1 : 2;
                v = strtol(eq + 1, &end, 10);
                if (end == eq + 1 || *end || v < 0 || v > (k == 0 ? 1 : k == 1 ? 3 : 4)) pm_log_w("options: skip key '%s' value '%s'", line, eq + 1);
                else { v1set[k] = 1; v1val[k] = (int)v; }
                continue;
            }
            if (!strncmp(line, "map.", 4)) { /* F11-5: map.<3DS input>=<N64 button> */
                int in, bt;
                for (in = 0; in < PM_NIN && strcmp(line + 4, pm_in_name[in]); in++) {}
                for (bt = 0; bt < N_BTN && strcmp(eq + 1, n64_btn[bt].name); bt++) {}
                if (in == PM_NIN || bt == N_BTN) pm_log_w("options: skip key '%s' value '%s'", line, eq + 1);
                else { pm_map[in] = n64_btn[bt].mask; pm_log("options: map %s = %s", line + 4, eq + 1); }
                continue;
            }
            if (!strcmp(line, "dpad_mode")) { /* UI1c */
                int m;
                for (m = 0; m < 3 && strcmp(eq + 1, dpad_name[m]); m++) {}
                if (m == 3) pm_log_w("options: skip key '%s' value '%s'", line, eq + 1); else pm_opt.dpad_mode = m;
                continue;
            }
            if (!strcmp(line, "escmode")) { /* ESCAPE2 */
                int m;
                for (m = 0; m < PM_ESC_COUNT && strcmp(eq + 1, esc_name[m]); m++) {}
                if (m == PM_ESC_COUNT) pm_log_w("options: skip key '%s' value '%s'", line, eq + 1); else pm_opt.esc_mode = m;
                continue;
            }
            if (!strcmp(line, "dz_pad") || !strcmp(line, "dz_cs") || !strcmp(line, "rep_delay") || !strcmp(line, "rep_rate")) { /* PT61, PT60 */
                int k = !strcmp(line, "dz_pad") ? 0 : !strcmp(line, "dz_cs") ? 1 : !strcmp(line, "rep_delay") ? 2 : 3;
                static const int lo[4] = { 0, 0, 200, 50 }, hi[4] = { 50, 50, 1000, 500 };
                int* tf = k == 0 ? &pm_opt.dz_pad : k == 1 ? &pm_opt.dz_cs : k == 2 ? &pm_opt.rep_delay : &pm_opt.rep_rate;
                v = strtol(eq + 1, &end, 10);
                if (end == eq + 1 || *end || v < lo[k] || v > hi[k]) pm_log_w("options: skip key '%s' value '%s'", line, eq + 1); else *tf = (int)v;
                continue;
            }
            if (!strcmp(line, "profmode")) { /* PROFROW */
                int m;
                for (m = 0; m < 3 && strcmp(eq + 1, prof_name[m]); m++) {}
                if (m == 3) pm_log_w("options: skip key '%s' value '%s'", line, eq + 1); else { prof_row = sv_prof = m; ini_bits |= 16; }
                continue;
            }
            if (!strcmp(line, "warp")) { /* PT01b: an old file can hold warp=. A boot-time warp is only for the debug switches. */
                pm_log_w("options: warp= ignored at boot (value '%s')", eq + 1);
                continue;
            }
            if (!strcmp(line, "hudint")) { /* HUDINT: HUD memory rows refresh interval in ms, one of the five steps */
                v = strtol(eq + 1, &end, 10);
                if (end == eq + 1 || *end || (v != 250 && v != 500 && v != 1000 && v != 2000 && v != 5000)) pm_log_w("options: skip key '%s' value '%s'", line, eq + 1);
                else pm_opt.hud_ms = (int)v;
                continue;
            }
            if (!strcmp(line, "game_fps") || !strcmp(line, "disp_fps")) { /* R2d: 25 or 30 game steps a second, 50 or 60 display frames a second */
                int gk = !strcmp(line, "game_fps");
                v = strtol(eq + 1, &end, 10);
                if (end == eq + 1 || *end || (gk ? !pm_game_fps_ok((int)v) : !pm_disp_fps_ok((int)v))) pm_log_w("options: skip key '%s' value '%s'", line, eq + 1);
                else if (gk) pm_opt.game_fps = (int)v; else pm_opt.disp_fps = (int)v;
                continue;
            }
            fld = opt_field(line);
            v = strtol(eq + 1, &end, 10);
            if (!fld || end == eq + 1 || *end || v < 0 || v > (fld == &pm_opt.fps60 ? 2 : 1)) { /* FSKIP: fps60 is 0, 1 or 2 */
                pm_log_w("options: skip key '%s' value '%s'", line, eq + 1);
                continue;
            }
            *fld = (int)v;
        }
        fclose(f);
        if (ver < 2) { /* LOG5 migration, version 1: log -> log_on, loglevel -> live and disk level, conlevel 4 -> con off (-1), 0..3 kept */
            if (v1set[0]) { pm_opt.log = v1val[0]; ini_bits |= 1; }
            if (v1set[1]) { pm_opt.livelevel = pm_opt.disklevel = v1val[1]; ini_bits |= 6; }
            if (v1set[2]) { pm_opt.conlevel = v1val[2] == 4 ? -1 : v1val[2]; ini_bits |= 8; }
            migrated = 1;
        }
    }
    sv_log = pm_opt.log;
    sv_live = pm_opt.livelevel;
    sv_disk = pm_opt.disklevel;
    sv_con = pm_opt.conlevel;
    sv_prof_disk = pm_opt.prof_disk;
    {   /* ARG1, LOG5: precedence launch argument > saved option (options.ini) > built-in default. The switches set this run only (pm_opt is
         * read back from the queue), sv_* keep the saved values. Runs before pm_ph_init (pm_main.c), so phase, prof, pmu and fsplit read the final gate. */
        pm_log_set_levels(pm_opt.log, pm_opt.livelevel, pm_opt.disklevel, pm_opt.conlevel);
        pm_log_set_prof_disk(pm_opt.prof_disk);
        pm_log_apply_switch_levels(); /* LOG3: livelevel, disklevel, conlevel switches win over the saved levels */
        pm_opt.prof_disk = pm_log_get_prof_disk(); /* U2: profdisk switch */
        pm_opt.log = pm_log_logging();
        pm_opt.livelevel = pm_log_live_level();
        pm_opt.disklevel = pm_log_disk_level();
        pm_opt.conlevel = pm_log_con_level();
    }
    { /* CFG-1: the source of each level: F when a launch word or debug3ds.txt sets it this run (the switch wins over the saved value) */
        char v[16];
        int fl = pm_debug_value("log", v, sizeof v), fll = pm_debug_value("loglevel", v, sizeof v), fv = pm_debug_value("livelevel", v, sizeof v);
        int fd = pm_debug_value("disklevel", v, sizeof v), fc = pm_debug_value("conlevel", v, sizeof v);
        src_lv[0] = fll || fv ? 'F' : ini_bits & 2 ? 'I' : 'D';
        src_lv[1] = fll || fd ? 'F' : ini_bits & 4 ? 'I' : 'D';
        src_lv[2] = fc ? 'F' : ini_bits & 8 ? 'I' : 'D';
        pm_log_w("options: src log %c live %c disk %c con %c", fl ? 'F' : ini_bits & 1 ? 'I' : 'D', src_lv[0], src_lv[1], src_lv[2]);
    }
    pm_log("options: fps60=%d wide=%d hud=%d stats=%d nofog=%d nolight=%d (%s)", pm_opt.fps60, pm_opt.wide, pm_opt.dbg_hud,
           pm_opt.dbg_stats, pm_opt.dbg_nofog, pm_opt.dbg_nolight, have ? (from_txt ? "read from options.txt, written as options.ini" : "read from options.ini") : "defaults");
    pm_log_w("options: levels run log_on=%d live=%d disk=%d con=%d saved log_on=%d live=%d disk=%d con=%d ini version %d migrated %d", pm_opt.log, pm_opt.livelevel, pm_opt.disklevel, pm_opt.conlevel, sv_log, sv_live, sv_disk, sv_con, ver, migrated); /* LOG5: the run levels after the switches, and the saved ones */
    pm_log_i("options: boot dz_cs=%d rep_delay=%d rep_rate=%d hud_ms=%d live=%d disk=%d conlevel=%d log=%d", pm_opt.dz_cs, pm_opt.rep_delay,
             pm_opt.rep_rate, pm_opt.hud_ms, sv_live, sv_disk, sv_con, sv_log); /* OPTFIX: the saved values, as read from options.ini or the defaults */
    pm_log_switch("nofog", pm_opt.dbg_nofog); /* a debug word that the code reads each frame */
    { extern int pm_nofog; pm_nofog = pm_opt.dbg_nofog || pm_debug_has("nofog"); }
    seed_boot = pm_opt.fixedseed;
    pm_log_switch("nolight", pm_opt.dbg_nolight);
    if (!have || from_txt || migrated) pm_options_write(); /* LOG5: a version 1 file is written as version 2 */
}

/* F11-3: the panel. nofog is live. nolight is cached in the former pm_gbi.c at first use, so it takes effect at the next boot. */
static int changed;
void pm_options_touch(void) { changed = 1; }

/* PROFROW: a row change saves the mode and applies it at the next drawn frame. */
static void prof_set(int m) {
    prof_row = sv_prof = m;
    prof_src = 'I';
    pm_options_touch();
    pm_prof_row_set(m);
    pm_log("options: profiling %s", prof_name[m]);
    if (m) { pm_opt.log = sv_log = 0; pm_log_set_file(0); } /* U2: Profiling turns logging off (one choice) */
    panel_echo();
}
/* PROFROW: at boot a launch word (prof or phase) sets this run's mode, as ARG1 does for the log. Without one the saved mode is applied. */
void pm_options_prof_boot(void) {
    /* CFG-1: prof=off|0 and phase=off|0 are this run with no profiling (the saved mode is not applied). The launch words win over the saved mode. */
    int pm = pm_debug_mode("prof"), ph = pm_debug_mode("phase");
    if (pm == 1) prof_row = 1; /* the launch word sets this run only */
    else if (ph == 1) { prof_row = 2; pm_prof_row_set(2); }
    else if (pm == 0 || ph == 0) prof_row = 0;
    else { prof_row = sv_prof; if (prof_row) pm_prof_row_set(prof_row); }
    prof_src = pm >= 0 || ph >= 0 ? 'F' : ini_bits & 16 ? 'I' : 'D';
    if (prof_row) pm_opt.log = 0; /* U2: Profiling and logging are one choice; this run has logging off */
    pm_log_w("options: run prof %s src %c", prof_name[prof_row], prof_src);
    panel_echo();
}

int pm_options_get(int row) {
    if (row == 8) return pm_opt.fixedseed;
    if (row == 9) return pm_opt.fskip; /* FS1: frame skip */
    if (row == 10) return pm_opt.pos_hud; /* POSHUD */
    if (row == 12) return pm_opt.poslog; /* MN7 rest: Position log combo */
    int* f = row == 0 ? &pm_opt.fps60 : row == 1 ? &pm_opt.wide : row == 2 ? &pm_opt.dbg_hud : row == 3 ? &pm_opt.dbg_stats
           : row == 4 ? &pm_opt.dbg_nofog : row == 5 ? &pm_opt.dbg_nolight : NULL;
    return f ? *f : 0;
}

/* MENUGEN: Resolution Mode, the value of option wide: 0 Native (4:3), 1 Widescreen (pm_wide), 2 Fullscreen (pm_stretch). Cycles Native, Fullscreen, Widescreen. */
static const char* res_name(void) { return pm_opt.wide == 2 ? "Fullscreen" : pm_opt.wide == 1 ? "Widescreen" : "Native"; }
void pm_options_flip(int row) {
    if (row == 8) { pm_opt.fixedseed = !pm_opt.fixedseed; changed = 1; return; } /* F11-7: takes effect at the next boot */
    if (row == 1) {
        extern int pm_wide, pm_wide_cfg, pm_stretch, pm_stretch_cfg, pm_wout;
        pm_opt.wide = pm_opt.wide == 0 ? 2 : pm_opt.wide == 2 ? 1 : 0;
        changed = 1;
        pm_wide_cfg = pm_opt.wide == 1 || pm_debug_has("wide");
        pm_stretch_cfg = pm_opt.wide == 2;
        { /* FSFRONT: live, with the flags of the current mode (front modes stay Fullscreen; pm_aspect_for_mode, game_modes.c) */
            extern void pm_aspect_for_mode(short mode, int* wide, int* stretch);
            extern short get_game_mode(void);
            int w_, s_;
            pm_aspect_for_mode(get_game_mode(), &w_, &s_);
            pm_wide = w_; pm_stretch = s_;
        }
        pm_wout = pm_wide || pm_stretch;
        pm_log("options: live row 1 value %d (%s)", pm_opt.wide, res_name());
        return;
    }
    if (row == 9) { pm_opt.fskip = !pm_opt.fskip; pm_fskip_set(pm_opt.fskip); changed = 1; return; }
    if (row == 10) { pm_opt.pos_hud = !pm_opt.pos_hud; changed = 1; return; } /* POSHUD: the Debug tab row 8 */
    if (row == 12) { pm_opt.poslog = !pm_opt.poslog; changed = 1; return; } /* MN7 rest: the combo logs a position line */
    if (row == 0) { /* FSKIP: Off, On, Dynamic. On and Dynamic both run the interpolation; the mode is read at each drawn step */
        extern int pm_interp_want;
        pm_opt.fps60 = pm_fps_next(pm_opt.fps60);
        pm_interp_want = pm_opt.fps60 != PM_FPS_OFF;
        changed = 1;
        pm_log("options: live row 0 value %d (%s)", pm_opt.fps60, pm_fps_name(pm_opt.fps60));
        return;
    }
    int* f = row == 0 ? &pm_opt.fps60 : row == 1 ? &pm_opt.wide : row == 2 ? &pm_opt.dbg_hud : row == 3 ? &pm_opt.dbg_stats
           : row == 4 ? &pm_opt.dbg_nofog : row == 5 ? &pm_opt.dbg_nolight : NULL;
    if (!f) return;
    *f = !*f;
    changed = 1;
    {   /* F11-10: apply now */
        extern int pm_interp_want, pm_nolight, pm_nofog;
        if (row == 0) pm_interp_want = *f; /* next game step */
        if (row == 5) pm_nolight = *f || pm_debug_has("nolight");
        if (row == 4) pm_nofog = *f || pm_debug_has("nofog");
        if (row == 4 || row == 5) nd_mc_flush_all(); /* MENUGEN part 2: cached native models keep the fog and light of their build */
        pm_log("options: live row %d value %d", row, *f);
    }
    if (row == 4) pm_log_switch("nofog", *f);
    if (row == 5) pm_log_switch("nolight", *f);
}

void pm_options_close(void) {
    if (!changed) return;
    changed = 0;
    pm_log("options: fps60=%d wide=%d hud=%d stats=%d nofog=%d nolight=%d (saved)", pm_opt.fps60, pm_opt.wide, pm_opt.dbg_hud,
           pm_opt.dbg_stats, pm_opt.dbg_nofog, pm_opt.dbg_nolight);
    pm_options_write();
}

/* Text to game message (0-9 = 0x10, A = 0x21, a = 0x41, '-' = 0x0D, ':' '<' '>' '_', space = 0xF7, end = 0xFD). Other characters become a space. */
const unsigned char* pm_options_msg(const char* t, int slot) {
    static unsigned char m[8][40];
    unsigned char* o = m[slot & 7];
    int n = 0;
    for (; *t && n < 38; t++, n++) {
        char c = *t;
        o[n] = c >= '0' && c <= '9' ? 0x10 + (c - '0') : c >= 'A' && c <= 'Z' ? 0x21 + (c - 'A') : c >= 'a' && c <= 'z' ? 0x41 + (c - 'a') : c == '-' ? 0x0D : c == ':' ? 0x1A : c == '<' ? 0x1C : c == '>' ? 0x1E : c == '_' ? 0x3F : 0xF7;
    }
    o[n] = 0xFD;
    return o;
}

/* BN1: "Build <n><suffix>" for the Options panel footer. */
const unsigned char* pm_options_build_msg(void) { return pm_options_msg("Build " PM_BUILD_STR, 7); }

/* UI1a, PT59: the rows of the Options panel in tabs. The file select panel (mode 0) and the Select menu (mode 1) use the same table, the same value code and
 * the same action code. Tab 0 General, tab 1 Controls, tab 2 Debug. The last row of each tab is Back. Mode 1 adds the rows that only make sense in the
 * port menu (Return to Title Screen, Exit to Homebrew) and its Warp now changes the map at once. */
enum { RW_FPS, RW_WIDE, RW_TITLE, RW_EXIT, RW_BACK, RW_DPAD, RW_RESET, RW_WARPAREA, RW_DZPAD, RW_DZCS, RW_RDELAY, RW_RRATE, RW_CLOSE, RW_BOSSFOLDER, RW_ESC, RW_SETUPF = 90, RW_CULLOFF = 91, RW_CULLNONE = 92, RW_CLIPUSER = 93, RW_MAP = 100, RW_DBG = 200, RW_GIVE = 300, RW_STAT = 310, RW_BOSS = 400, RW_PROF = 220, RW_CSTATS = 320, RW_CBADGES = 331, RW_CKEYS = 332, RW_HUDF = 340, RW_LOGF = 341, RW_RENDERF = 342, RW_GAMEF = 343, RW_BOSSBAT = 344, RW_PARTF = 345, RW_PART = 350, RW_SPAWNF = 346, RW_MOON = 370, RW_FADV = 390, RW_EQF = 362, RW_SPWF = 363, RW_INVF = 364, RW_BTLF = 365, RW_MERF = 366, RW_POSF = 367, RW_EQ = 3500, RW_SPW = 3510, RW_INV = 3520, RW_BTL = 3530, RW_MER = 3540, RW_POS = 3550, RW_CURP = 3560, RW_BATTLESF = 347, RW_LOGSUB = 348, RW_LOG = 3200, RW_BTLAREA = 2000, RW_BTLROW = 2100, RW_SPAWN = 1300, RW_BADGE = 900, RW_KEY = 1100, RW_SUB = 700, RW_WMAP = 800, RW_STORYF = 3400, RW_STORY = 3410, RW_TEXFF = 3570, RW_TEXF = 3580, RW_GFPS = PM_RW_GFPS, RW_DFPS = PM_RW_DFPS }; /* STORYMENU: RW_STORYF the Story progress folder row (Debug tab), RW_STORY + row its page rows */ /* RW_BADGE + row: the Badges folder, RW_KEY + row: Key items (row 0 Toggle all, row k item k-1) */
/* PT01c, MN6 rest: the Warp area folder rows (tab PM_OPT_SUB): RW_SUB + row, the presets first, then one row per area. RW_WMAP + row is a map row of an area page. */
int pm_dbgg_spawn_count(void); int pm_dbgg_spawn_id(int row); void pm_dbgg_spawn(int id);
const char* pm_partner_name(int i); const char* pm_partner_value(int i); int pm_dbgg_partner_on(int i); void pm_dbgg_partner_set(int i, int on); int pm_dbgg_partner_level(int i, int dir);
int pm_dbgg_level_over(void); int pm_dbgg_level_calc(void);
int pm_warp_top_count(void); int pm_warp_top_area(int r); int pm_warp_top_preset(int r); int pm_warp_top_row_area(int a); /* STORYMENU: pm_warp.c */
int pm_sp_count(int c); const char* pm_sp_chapter_name(int c); const char* pm_sp_label(int c, int i); int pm_sp_is_current(int c, int i); int pm_sp_current_chapter(void);
const char* pm_sp_current_label(void); int pm_sp_set(int c, int i); int pm_sp_step(int dir);
int pm_fa_get(void); void pm_fa_set(int on); /* FADV: frame advance row (pm_dbg_game.c) */
/* PROFILE: the Cheats folders (pm_dbg_game.c): values, steps and actions of the rows. Cheat bits: pm_cheat_get, pm_cheat_set. */
const char* pm_dbgg_eq_value(int k); void pm_dbgg_eq_step(int k, int dir);
const char* pm_dbgg_spw_value(int k); void pm_dbgg_spw_step(int k, int dir);
const char* pm_dbgg_inv_value(int k); void pm_dbgg_inv_step(int dir); void pm_dbgg_inv_fill(void);
const char* pm_dbgg_mer_value(int k); void pm_dbgg_mer_step(int k, int dir);
void pm_dbgg_instant_win(void);
const char* pm_dbgg_pos_value(int k); void pm_dbgg_pos_save(void); void pm_dbgg_pos_load(void);
const char* pm_dbgg_curpartner_value(void); void pm_dbgg_curpartner_step(int dir);
int pm_cheat_get(int k); void pm_cheat_set(int k, int on);
int pm_dbgg_item_count(int g); int pm_dbgg_item_id(int g, int row); int pm_dbgg_item_has(int g, int id); void pm_dbgg_item_set(int g, int id, int on); void pm_dbgg_toggle_all(int g); const char* pm_item_name(int id);
void pm_dbgg_count(int g, int* have, int* total); void pm_dbgg_give(int g); int pm_dbgg_stat_get(int k); void pm_dbgg_stat_step(int k, int dir);
static const char* const give_lbl[3] = { "Enable partners", "All badges", "All key items" };
static const char* const stat_lbl[8] = { "Max HP", "Max FP", "BP", "Level", "Coins", "Star points", "Star pieces", "Fortress keys" };
const char* const pm_lvl_name[5] = { "Error", "Warn", "Info", "Debug", "Off" }; /* Off: only the console level (conlevel 4) */
static const char* const dbg_lbl[11] = { "HUD", "Stats", "Disable Fog", "Disable Light", "", "", "Fixed Seed", "Frame skip", "Position HUD", "", "Position log combo" }; /* LOG5: rows 4, 5 and 9 are on the Logging page */
/* LOG5: the Logging page (sub kind 14). Row 0 Logging (pm_opt.log), rows 1 to 3 Live log, Log to disk, Console log (-1 off .. 3 debug).
 * Logging and Profiling are one choice (U2): Logging on turns Profiling off here, and Profiling on turns logging off (prof_set). */
void pm_options_touch(void);
static int* log_field(int id) { return id == RW_LOG + 1 ? &pm_opt.livelevel : id == RW_LOG + 2 ? &pm_opt.disklevel : &pm_opt.conlevel; }
static int lvl_step(int v, int dir) { int i = (v + 1 + dir + 5) % 5; return i - 1; } /* Off, Error, Warn, Info, Debug, wrap */
static void log_on_set(int on) {
    if (!on) pm_log("options: logging off"); /* logged while the queue is still on */
    pm_opt.log = sv_log = on != 0;
    if (on && prof_row) { prof_row = sv_prof = 0; prof_src = 'I'; pm_prof_row_set(0); } /* U2: logging on turns Profiling off */
    pm_log_set_levels(pm_opt.log, pm_opt.livelevel, pm_opt.disklevel, pm_opt.conlevel);
    src_lv[0] = src_lv[1] = src_lv[2] = 'I'; /* CFG-2: the menu values are the saved ones */
    pm_options_touch();
    if (on) pm_log("options: logging on");
    panel_echo();
}
static void prof_disk_set(int on) { /* U2: Profile to disk, the Logging page row 4 */
    pm_opt.prof_disk = sv_prof_disk = on != 0;
    pm_log_set_prof_disk(pm_opt.prof_disk);
    pm_options_touch();
}
static void log_level_set(int id, int v) {
    int* f = log_field(id);
    *f = v;
    if (f == &pm_opt.livelevel) sv_live = v; else if (f == &pm_opt.disklevel) sv_disk = v; else sv_con = v;
    pm_log_set_levels(pm_opt.log, pm_opt.livelevel, pm_opt.disklevel, pm_opt.conlevel);
    src_lv[f == &pm_opt.livelevel ? 0 : f == &pm_opt.disklevel ? 1 : 2] = 'I'; /* CFG-2 */
    pm_options_touch();
    panel_echo();
}
static int tab_ids(int tab, int mode, int* ids) {
    int n = 0, i;
    if (tab == 0) {
        ids[n++] = RW_DBG + 7; ids[n++] = RW_WIDE; ids[n++] = RW_FPS; ids[n++] = RW_GFPS; ids[n++] = RW_DFPS; /* Frame skip (option row 9), Resolution Mode, 60 FPS (MENUGEN order) */
        if (mode) { ids[n++] = RW_TITLE; ids[n++] = RW_EXIT; ids[n++] = RW_CLOSE; }
    } else if (tab == 1) {
        ids[n++] = RW_DPAD; ids[n++] = RW_DZPAD; if (pm_new3ds) ids[n++] = RW_DZCS; ids[n++] = RW_RDELAY; ids[n++] = RW_RRATE;
        for (i = 0; i < PM_NIN; i++) if (pm_new3ds || !(i == PM_IN_ZL || i == PM_IN_ZR || i >= PM_IN_CSUP)) ids[n++] = RW_MAP + i; /* O3DS: no ZL, ZR, C-Stick */
        ids[n++] = RW_RESET;
    } else if (tab == 2) { /* LAYOUT: Debug is a list of folders */
        ids[n++] = RW_WARPAREA; /* opens the Warp area folder */
        if (mode) ids[n++] = RW_STORYF; /* STORYMENU: Story Progress folder (Select menu only: it sets the game state) */
        ids[n++] = RW_HUDF; /* Debug HUD folder */
        ids[n++] = RW_LOGSUB; ids[n++] = RW_PROF; /* MENUGEN part 2: Logging page and Profiling, top rows */
        ids[n++] = RW_DBG + 2; ids[n++] = RW_DBG + 3; ids[n++] = RW_TEXFF; /* Disable Fog, Disable Light, Texture Filtering folder */
        ids[n++] = RW_DBG + 6; ids[n++] = RW_ESC; /* Fixed Seed, START+SELECT (ESCAPE2) */
        if (mode) ids[n++] = RW_SETUPF; /* SETUP6: Run first-time setup on next boot (Select menu only) */
        if (mode) ids[n++] = RW_CULLOFF; /* CULL4, FLK9: CPU cull (Select menu only, not saved) */
        if (mode) ids[n++] = RW_CULLNONE; /* CULL5: GPU cull none (Select menu only, not saved) */
        if (mode) ids[n++] = RW_CLIPUSER; /* CULL7: GPU user clip state (Select menu only, not saved) */
        if (mode) ids[n++] = RW_BOSSBAT; /* Start a Battle folder (Select menu only) */
    } else if (tab == 3) { /* PROFILE: Cheats tab (Select menu only), the top level folders in this order (folders end with " >") */
        ids[n++] = RW_MOON; /* Moon jump (On or Off) */
        ids[n++] = RW_SPAWNF; /* Spawn item folder */
        ids[n++] = RW_EQF; /* Equipment: boots, hammer, action commands */
        ids[n++] = RW_CSTATS; /* Stats: max HP, max FP, BP, Level, Coins, Star points, Star pieces, Fortress keys */
        ids[n++] = RW_PARTF; /* Partners: enable, current partner, one row per partner (owned, upgrade level) */
        ids[n++] = RW_SPWF; /* Star power: star spirits, star power, star beam */
        ids[n++] = RW_CBADGES; /* Badges folder */
        ids[n++] = RW_CKEYS; /* Key items folder */
        ids[n++] = RW_INVF; /* Inventory: item, fill */
        ids[n++] = RW_BTLF; /* Battle: infinite HP, FP, star power, no battles, perfect action commands, instant win */
        ids[n++] = RW_MERF; /* Merlee: spell type, casts left */
        ids[n++] = RW_POSF; /* Position: speed x2, save, load */
        ids[n++] = RW_FADV; /* Frame advance (On or Off, takes effect at the menu close) */
    }
    return n;
}
/* MN4: the folder page (tab PM_OPT_SUB) shows the Warp area rows (0) or the Boss rows (1). CH1: the Set Stats folder (2), stat ids below. */
static int sub_kind, sub_parent = -1; /* sub_parent: the folder kind a nested page was opened from (Boss, from Boss and Battles), else -1 */
/* LAYOUT: the Debug and Partners folders (sub kinds 5 to 10). Each row is a row id of this file; the folder rows of the tab are in fold_tab. */
static const int fl_bossbat[] = { RW_BATTLESF, RW_BOSSFOLDER }; /* BT2: Enemy Encounters, then Boss Battles (MENUGEN part 2) */
static const int fl_partners[] = { RW_GIVE + 0, RW_CURP, RW_PART + 1, RW_PART + 2, RW_PART + 3, RW_PART + 4, RW_PART + 5, RW_PART + 6, RW_PART + 7, RW_PART + 8, RW_PART + 9, RW_PART + 10, RW_PART + 11 }; /* CH4: Enable partners, then the 11 partners */
/* TEXF: Debug > Render > Texture filtering, RAM only (not saved). Filter: 0 Game (the G_TF bits), 1 Bilinear all, 2 Nearest all.
 * Texel centre: 0 Off, 1 On (+0.5 texel on bilinear draws, nd_model.c). Read by pm_tex.c and nd_model.c. */
int pm_texf_filter, pm_texf_centre;
int pm_clip_mode; /* CULL7: GPU user clip state (pm_clipmode.h), Select menu Debug tab, RAM only (not saved, 0 normal at boot). */
int pm_cull_none; /* CULL5: debug switch, Select menu Debug tab, RAM only (not saved, 0 at boot). 1: cullm_for (pm_gpu.c) returns GPU_CULL_NONE for every batch. */
int pm_cpu_cull; /* FLK9: the CPU cull switch (was pm_cull_off, CULL4): Select menu Debug tab, RAM only (not saved). 0 at boot: the GPU culls (no CPU triangle reject in nd_geom.c gv_tri_core, no object box cull in nd_shape.c dlc_box_out, dlc_out_view). 1: CPU cull on. */
int pm_nofog; /* MENUGEN part 3: Disable Fog (option row 4 or the nofog switch), read by nd_set.c (fog blend mix and fog factor) */
static const char* const texf_lbl[2] = { "Filter", "Texel centre" };
static const char* const texf_filt_name[3] = { "Game", "Bilinear all", "Nearest all" };
const char* pm_texf_value(int k) { return k == 0 ? texf_filt_name[pm_texf_filter] : pm_texf_centre ? "On" : "Off"; }
void pm_texf_step(int k, int dir) {
    if (k == 0) pm_texf_filter = (pm_texf_filter + (dir > 0 ? 1 : 2)) % 3;
    else pm_texf_centre = !pm_texf_centre;
    nd_mc_flush_all(); /* the texel centre is baked into the native model state (nd_model.c) */
    pm_log("texfilt: %d %s", k, pm_texf_value(k));
}
static const int fl_hud[] = { RW_DBG + 0, RW_DBG + 1, RW_DBG + 8, RW_DBG + 10 };
static const int fl_texf[] = { RW_TEXF + 0, RW_TEXF + 1 }; /* TEXF: Debug > Render > Texture filtering */
static const int fl_eq[] = { RW_EQ + 0, RW_EQ + 1, RW_EQ + 2 }; /* PROFILE: Equipment */
static const int fl_spw[] = { RW_SPW + 0, RW_SPW + 1, RW_SPW + 2 }; /* Star power */
static const int fl_inv[] = { RW_INV + 0, RW_INV + 1 }; /* Inventory */
static const int fl_btl[] = { RW_BTL + 0, RW_BTL + 1, RW_BTL + 2, RW_BTL + 3, RW_BTL + 4, RW_BTL + 5 }; /* Battle */
static const int fl_mer[] = { RW_MER + 0, RW_MER + 1 }; /* Merlee */
static const int fl_pos[] = { RW_POS + 0, RW_POS + 1, RW_POS + 2 }; /* Position */
/* the folder kinds index these tables directly (sub_kind): 5 to 10 the old folders, 16 to 21 the PROFILE folders */
static const int* const fl_ids[23] = { [5] = fl_bossbat, [6] = fl_partners, [7] = fl_hud, [22] = fl_texf,
    [16] = fl_eq, [17] = fl_spw, [18] = fl_inv, [19] = fl_btl, [20] = fl_mer, [21] = fl_pos };
static const int fl_n[23] = { [5] = 2, [6] = 13, [7] = 4, [22] = 2, [16] = 3, [17] = 3, [18] = 2, [19] = 6, [20] = 2, [21] = 3 };
static const char* const fl_name[23] = { [5] = "Start a Battle", [6] = "Partners", [7] = "Debug HUD", [22] = "Texture Filtering",
    [11] = "Spawn item", [16] = "Equipment", [17] = "Star power", [18] = "Inventory", [19] = "Battle", [20] = "Merlee", [21] = "Position" };
/* PROFILE: labels of the folder rows and the cheat bits of the Battle and Position rows (pm_cheat_* index) */
static const char* const eq_lbl[3] = { "Boots", "Hammer", "Action commands" };
static const char* const spw_lbl[3] = { "Star spirits", "Star power", "Star beam" };
static const char* const inv_lbl[2] = { "Inventory item", "Fill inventory" };
static const char* const btl_lbl[6] = { "Infinite HP", "Infinite FP", "Infinite star power", "No battles", "Perfect action commands", "Instant win" };
static const char* const mer_lbl[2] = { "Spell type", "Casts left" };
static const char* const pos_lbl[3] = { "Speed x2", "Save position", "Load position" };
static const int btl_cheat[5] = { 0, 1, 2, 3, 5 }; /* Infinite HP, FP, star power, No battles, Perfect action commands (pm_dbg_game.c cheat_name) */
#define PM_CHEAT_SPEED 4 /* Speed x2 */
static const struct { int id, kind; const char* name; } fold_tab[] = {
    { RW_BOSSBAT, 5, "Start a Battle >" }, { RW_PARTF, 6, "Partners >" }, { RW_HUDF, 7, "Debug HUD >" },
    { RW_SPAWNF, 11, "Spawn item >" }, { RW_LOGSUB, 14, "Logging >" },
    { RW_TEXFF, 22, "Texture Filtering >" }, { RW_EQF, 16, "Equipment >" }, { RW_SPWF, 17, "Star power >" }, { RW_INVF, 18, "Inventory >" }, { RW_BTLF, 19, "Battle >" }, { RW_MERF, 20, "Merlee >" }, { RW_POSF, 21, "Position >" } };
static int fold_index(int id) { for (unsigned k = 0; k < sizeof fold_tab / sizeof fold_tab[0]; k++) if (fold_tab[k].id == id) return (int)k; return -1; }
static const int setstat_k[8] = { 0, 1, 2, 3, 4, 5, 6, 7 }; /* Max HP, Max FP, BP, Level, Coins, Star points, Star pieces, Fortress keys (PROFILE: the Stats folder) */
#define SETSTAT_N ((int)(sizeof setstat_k / sizeof setstat_k[0]))
int pm_optui_sub_kind(void) { return sub_kind; }
static int bt_row; /* BT2: the area row the formation page was opened from */
int pm_battle_area_count(void); int pm_battle_area_rows(int a); int pm_battle_area_item(int a, int r); const char* pm_battle_area_name(int a); const char* pm_battle_label(int k); int pm_battle_launch(int k);
/* Set Stats: the Level row (setstat_k 3) is read only, the cursor skips it */
int pm_optui_readonly(int tab, int row) { return tab == PM_OPT_SUB && sub_kind == 2 && row >= 0 && row < SETSTAT_N && setstat_k[row] == 3; }
/* LOG5: the Logging page rows Live log, Log to disk, Console log grey while logging is off (Profiling is on or logging is off). Cursor skip and colour. */
int pm_optui_grey(int tab, int row) { return tab == PM_OPT_SUB && ((sub_kind == 14 && row >= 1 && row <= 3 && !pm_opt.log) || (sub_kind == 7 && (row == 1 || row == 2) && !pm_opt.dbg_hud)); } /* Stats, Position HUD draw only with HUD on (pm_main.c:844) */
/* Set Stats: HP, FP, BP and Level draw in red when the computed level is above 27 */
int pm_optui_red(int tab, int row) { return tab == PM_OPT_SUB && sub_kind == 2 && row >= 0 && row < 4 && pm_dbgg_level_over(); }
/* MN6: the Warp area folder opens on a warning page (B warps on, any other key backs out). MN6 rest: the folder has two levels. Level 1 lists
 * the presets and the areas; A on an area opens its page (level 2, sub_area = area index): one row per map, < > moves the entry, A warps.
 * The last area row and the last map row of the warp memory are kept in RAM (not saved), entering again restores them and logs it. */
static int warp_warn, warp_last_row, sub_area = -1, warp_mem_area = -1, warp_mem_row;
/* MENUMEM: the key of the submenu row memory (pm_options_ui.c sub_mem): kind * 130 + area + 1, area -1 (the list) to 128. Range 0 to 22 * 130 + 129. */
int pm_optui_sub_key(void) { int a = sub_area < -1 ? -1 : sub_area > 128 ? 128 : sub_area; return sub_kind * 130 + a + 1; }
static char sub_nm[48];
int pm_optui_warn(void) { return warp_warn; }
void pm_optui_warn_confirm(void) { warp_warn = 0; }
static int warp_seen; /* MENUGEN part 2: the warp warning is shown once per session (first Warp area open) */
/* B or A on the folder: a level 2 page pops to the area list and returns that area row (>= 0); a level 1 page closes the folder (-1). */
int pm_optui_sub_pop(int row) {
    if (sub_kind == 15) { /* STORYMENU: a chapter page goes back to the chapter list (its row), the list closes the folder */
        int c = sub_area;
        if (c >= 0) { sub_area = -1; return c; }
        return -1;
    }
    if (sub_kind == 14) { sub_parent = -1; if (!sub_kind) warp_last_row = row; warp_warn = 0; return -1; } /* LOG5, MENUGEN part 2: the Logging page is a top row of the Debug tab, B closes it to the tab */
    if (sub_kind == 13) { sub_kind = 12; sub_area = -1; return bt_row; } /* BT2: formations back to the area list */
    if (sub_kind == 12) { sub_kind = 5; sub_parent = -1; return 1; } /* BT2: area list back to Boss and Battles (row 1, Battles) */
    if (sub_kind == 1 && sub_parent == 5) { sub_kind = 5; sub_parent = -1; warp_warn = 0; return 0; } /* LAYOUT: Boss page back to Boss and Battles (row 0) */
    if (!sub_kind && sub_area >= 0) {
        warp_mem_area = sub_area; warp_mem_row = row;
        sub_area = -1;
        warp_last_row = pm_warp_top_row_area(warp_mem_area);
        return warp_last_row;
    }
    if (!sub_kind) warp_last_row = row;
    warp_warn = 0;
    return -1;
}
int pm_optui_sub_restore(void) {
    int r = warp_last_row;
    if (sub_kind || r < 0) return 0;
    if (r >= pm_warp_top_count()) return 0;
    pm_log("menu: warp sub restore area %d row %d", pm_warp_top_area(r), r); /* area -1: a preset row */
    return r;
}
/* MN6 rest: an area page opens (level 2). The cursor goes to the map row of the warp memory when it was this area, else row 0. */
static int sp_cursor(int c) { /* STORYMENU: the row of the current point in chapter c, else 0 */
    int i, n = pm_sp_count(c);
    for (i = 0; i < n; i++) if (pm_sp_is_current(c, i)) return i;
    return 0;
}
int pm_optui_sub_enter(void) {
    int r = warp_mem_area == sub_area ? warp_mem_row : 0, n = pm_warp_area_size(sub_area);
    if (sub_kind == 15) { pm_log("menu: story chapter %d", sub_area); return sp_cursor(sub_area); }
    if (r < 0 || r >= n) r = 0;
    pm_log("menu: warp area %d maps %d row %d", sub_area, n, r);
    return r;
}
int pm_optui_sub_level(void) { return sub_area >= 0 && (!sub_kind || sub_kind == 15) ? 2 : 1; }
const char* pm_optui_sub_name(void) {
    if (sub_kind == 15) { /* STORYMENU */
        if (sub_area < 0) return "Story progress";
        snprintf(sub_nm, sizeof sub_nm, "Story progress > %s", pm_sp_chapter_name(sub_area));
        return sub_nm;
    }
    if (sub_kind == 3) return "Badges";
    if (sub_kind == 4) return "Key items";
    if (sub_kind == 2) return "Stats";
    if (sub_kind == 12) return "Start a Battle > Enemy Encounters";
    if (sub_kind == 13) { static char bn[64]; snprintf(bn, sizeof bn, "Start a Battle > Enemy Encounters > %s", pm_battle_area_name(sub_area)); return bn; }
    if (sub_kind == 14) return "Logging";
    if (sub_kind >= 5) return fl_name[sub_kind];
    if (sub_kind == 1) return sub_parent == 5 ? "Start a Battle > Boss Battles" : "Boss Battles";
    if (sub_area < 0) return "Warp area";
    snprintf(sub_nm, sizeof sub_nm, "Warp area > %s", pm_warp_area_name(sub_area));
    return sub_nm;
}
/* MN6 rest: the entry of map k as shown and used (clamped to the entry count of the map). */
static int wmap_entry(int k) {
    int n = pm_warp_map_entries(k), e = pm_warp_entry_get(k);
    return e < n ? e : 0;
}
/* STORYMENU: the Story progress folder (sub kind 15, opened from Debug). Level 1 (sub_area < 0): rows 0 to 9 the chapters, row 10 the current
 * point (display), rows 11 and 12 one point back and forward. Level 2 (sub_area = chapter): one row per point; A sets it (pm_sp_set). */
static char sp_now[48];
static const char* story_label(int row) {
    if (sub_area >= 0) { /* the page is the chapter: the "CHn " prefix goes, so the value column stays on the screen */
        const char* s = pm_sp_label(sub_area, row);
        return strncmp(s, "CH", 2) == 0 ? s + 4 : s;
    }
    if (row < 10) return pm_sp_chapter_name(row);
    if (row == 10) { snprintf(sp_now, sizeof sp_now, "Now: %s", pm_sp_current_label()); return sp_now; }
    return row == 11 ? "One point back" : "One point forward";
}
static const char* story_value(int row) {
    if (sub_area >= 0) return pm_sp_is_current(sub_area, row) ? "now" : "A: set";
    if (row < 10) return "A: open";
    if (row == 10) return NULL;
    return "A: step";
}
static int story_act(int row) {
    if (sub_area >= 0) { pm_sp_set(sub_area, row); return 0; }
    if (row < 10) { sub_area = row; return 8; }
    if (row == 11) pm_sp_step(-1);
    else if (row == 12) pm_sp_step(1);
    return 0;
}
/* CH2, CH3: a folder row of Badges (group 1) or Key items (group 2). Returns the row k (0 Toggle all, k item k-1) or -1 when id is no folder row. */
static int folder_row(int id, int* g) {
    if (id >= RW_KEY && id < RW_KEY + 200) { *g = 2; return id - RW_KEY; }
    if (id >= RW_BADGE && id < RW_BADGE + 200) { *g = 1; return id - RW_BADGE; }
    return -1;
}
static int row_id(int tab, int row, int mode) {
    int ids[48], n;
    if (tab == PM_OPT_SUB && sub_kind == 15) return RW_STORY + row; /* STORYMENU */
    if (tab == PM_OPT_SUB && sub_kind == 11) return RW_SPAWN + row; /* CH5 */
    if (tab == PM_OPT_SUB && sub_kind == 12) return RW_BTLAREA + row; /* BT2 */
    if (tab == PM_OPT_SUB && sub_kind == 13) return RW_BTLROW + pm_battle_area_item(sub_area, row);
    if (tab == PM_OPT_SUB && sub_kind == 14) return RW_LOG + row; /* LOG5 */
    if (tab == PM_OPT_SUB && sub_kind >= 5) return row >= 0 && row < fl_n[sub_kind] ? fl_ids[sub_kind][row] : RW_BACK;
    if (tab == PM_OPT_SUB && sub_kind == 2) return RW_STAT + setstat_k[row];
    if (tab == PM_OPT_SUB && sub_kind == 3) return RW_BADGE + row;
    if (tab == PM_OPT_SUB && sub_kind == 4) return RW_KEY + row;
    if (tab == PM_OPT_SUB) return sub_kind ? RW_BOSS + row : sub_area >= 0 ? RW_WMAP + row : RW_SUB + row;
    n = tab_ids(tab, mode, ids);
    return row >= 0 && row < n ? ids[row] : RW_BACK;
}
/* MN3: one armed row (Return to Title or Exit to Homebrew Menu). First A arms, the second A on the same row runs it. */
static int armed_id;
void pm_optui_disarm(void) { armed_id = 0; }
int pm_optui_alert(int tab, int row, int mode) { int id = row_id(tab, row, mode); return armed_id && id == armed_id; }
int pm_optui_rows(int tab, int mode) {
    int ids[48];
    if (tab == PM_OPT_SUB && warp_warn) return 2;
    if (tab == PM_OPT_SUB && sub_kind == 15) return sub_area >= 0 ? pm_sp_count(sub_area) : 13; /* STORYMENU: 10 chapters, current, 2 steps */
    if (tab == PM_OPT_SUB) return sub_kind == 12 ? pm_battle_area_count() : sub_kind == 13 ? pm_battle_area_rows(sub_area) : sub_kind == 11 ? pm_dbgg_spawn_count() : sub_kind == 14 ? 5 : sub_kind >= 5 ? fl_n[sub_kind] : sub_kind >= 3 ? 1 + pm_dbgg_item_count(sub_kind == 3 ? 1 : 2) : sub_kind == 2 ? SETSTAT_N : sub_kind ? pm_boss_count() : sub_area >= 0 ? pm_warp_area_size(sub_area) : pm_warp_top_count();
    return tab_ids(tab, mode, ids);
}
const char* pm_optui_label(int tab, int row, int mode) {
    int id, g = 1;
    if (tab == PM_OPT_SUB && warp_warn) return row == 0 ? "Warping is dangerous." : "A warp can break the save file.";
    if (tab == PM_OPT_SUB && sub_kind == 15) return story_label(row); /* STORYMENU */
    id = row_id(tab, row, mode);
    if (id == RW_STORYF) return "Story Progress >"; /* STORYMENU */
    if (id >= RW_LOG && id < RW_LOG + 5) { static const char* const ll[5] = { "Logging", "Live log", "Log to disk", "Console log", "Profile to disk" }; return ll[id - RW_LOG]; } /* LOG5, U2 */
    if (id == RW_CSTATS) return "Stats >";
    if (id == RW_CBADGES) return "Badges >";
    if (id == RW_CKEYS) return "Key items >";
    if (fold_index(id) >= 0) return fold_tab[fold_index(id)].name;
    if (id > RW_PART && id <= RW_PART + 11) return pm_partner_name(id - RW_PART); /* CH4 */
    if (id >= RW_SPAWN && id < RW_SPAWN + 200) return pm_item_name(pm_dbgg_spawn_id(id - RW_SPAWN)); /* CH5 */
    if (id == RW_MOON) return "Moon jump"; /* CH6 */
    if (id == RW_FADV) return "Frame advance"; /* FADV */
    if (id == RW_BATTLESF) return "Enemy Encounters >"; /* BT2 */
    if (id >= RW_BTLAREA && id < RW_BTLAREA + 100) return pm_battle_area_name(id - RW_BTLAREA); /* BT2 */
    if (id >= RW_BTLROW && id < RW_BTLROW + 1000) return pm_battle_label(id - RW_BTLROW); /* BT2 */
    if (id >= RW_EQ && id < RW_EQ + 3) return eq_lbl[id - RW_EQ]; /* PROFILE: the folders */
    if (id >= RW_SPW && id < RW_SPW + 3) return spw_lbl[id - RW_SPW];
    if (id >= RW_INV && id < RW_INV + 2) return inv_lbl[id - RW_INV];
    if (id >= RW_BTL && id < RW_BTL + 6) return btl_lbl[id - RW_BTL];
    if (id >= RW_MER && id < RW_MER + 2) return mer_lbl[id - RW_MER];
    if (id >= RW_POS && id < RW_POS + 3) return pos_lbl[id - RW_POS];
    if (id == RW_CURP) return "Current partner";
    if (id >= RW_TEXF && id < RW_TEXF + 2) return texf_lbl[id - RW_TEXF];
    if (folder_row(id, &g) >= 0) return folder_row(id, &g) == 0 ? "Toggle all" : pm_item_name(pm_dbgg_item_id(g, folder_row(id, &g) - 1));
    if (id >= RW_WMAP) return pm_warp_map_name(pm_warp_area_map(sub_area, id - RW_WMAP));
    if (id >= RW_SUB) { int r = id - RW_SUB, a = pm_warp_top_area(r); return a >= 0 ? pm_warp_area_name(a) : pm_warp_preset_name(pm_warp_top_preset(r)); } /* STORYMENU: top rows */
    if (id == RW_PROF) return "Profiling";
    if (id >= RW_BOSS) return pm_boss_label(id - RW_BOSS);
    if (id >= RW_STAT) return stat_lbl[id - RW_STAT];
    if (id >= RW_GIVE) return give_lbl[id - RW_GIVE];
    if (id >= RW_DBG) return dbg_lbl[id - RW_DBG];
    if (id >= RW_MAP) return pm_in_name[id - RW_MAP];
    switch (id) {
        case RW_FPS: return "60 FPS";
        case RW_GFPS: return "Game speed";
        case RW_DFPS: return "Display speed";
        case RW_WIDE: return "Resolution Mode";
        case RW_TITLE: return "Return to Title Screen";
        case RW_CLOSE: return "Close game";
        case RW_EXIT: return "Exit to Homebrew Menu";
        case RW_DPAD: return "D-PAD";
        case RW_ESC: return "START+SELECT";
        case RW_CULLOFF: return "CPU cull (Off: GPU culls)"; /* CULL4, FLK9 */
        case RW_CULLNONE: return "GPU cull none (RAM only)"; /* CULL5 */
        case RW_CLIPUSER: return "GPU user clip (RAM only)"; /* CULL7 */
        case RW_DZPAD: return "Circle pad dead zone";
        case RW_DZCS: return "C-Stick dead zone";
        case RW_RDELAY: return "Repeat delay";
        case RW_RRATE: return "Repeat rate";
        case RW_RESET: return "Reset controls";
        case RW_SETUPF: return "Run first-time setup on next boot"; /* SETUP6 */
        case RW_WARPAREA: return "Warp area";
        case RW_BOSSFOLDER: return "Boss Battles >";
        default: return "Back";
    }
}
const char* pm_optui_value(int tab, int row, int mode) {
    int id, g = 1;
    if (tab == PM_OPT_SUB && warp_warn) return NULL;
    if (tab == PM_OPT_SUB && sub_kind == 15) return story_value(row); /* STORYMENU */
    id = row_id(tab, row, mode);
    if (id == RW_STORYF) return "A: open"; /* STORYMENU */
    if (id == RW_SETUPF) return pm_setup_force_has(PM_FORCE_PATH) ? "Set for next boot" : "A: set"; /* SETUP6: the file shows the state */
    if (id >= RW_LOG && id < RW_LOG + 5) return id == RW_LOG + 4 ? (pm_opt.prof_disk ? "On" : "Off") : id == RW_LOG ? (pm_opt.log ? "On" : "Off") : pm_lvl_name[*log_field(id) < 0 || *log_field(id) > 3 ? 4 : *log_field(id)]; /* LOG5 */
    if (id == RW_CSTATS || id == RW_CBADGES || id == RW_CKEYS || fold_index(id) >= 0) return "A: open";
    if (id > RW_PART && id <= RW_PART + 11) return pm_partner_value(id - RW_PART); /* CH4 */
    if (id >= RW_SPAWN && id < RW_SPAWN + 200) return "A: spawn"; /* CH5 */
    if (id == RW_BATTLESF || (id >= RW_BTLAREA && id < RW_BTLAREA + 100)) return "A: open"; /* BT2 */
    if (id >= RW_BTLROW && id < RW_BTLROW + 1000) return "A: fight"; /* BT2 */
    if (id == RW_MOON) return pm_cheat_moon_get() ? "On" : "Off"; /* CH6 */
    if (id == RW_FADV) return pm_fa_get() ? "On" : "Off"; /* FADV */
    if (id >= RW_EQ && id < RW_EQ + 3) return pm_dbgg_eq_value(id - RW_EQ); /* PROFILE: the folders */
    if (id >= RW_SPW && id < RW_SPW + 3) return pm_dbgg_spw_value(id - RW_SPW);
    if (id >= RW_INV && id < RW_INV + 2) return pm_dbgg_inv_value(id - RW_INV);
    if (id >= RW_BTL && id < RW_BTL + 5) return pm_cheat_get(btl_cheat[id - RW_BTL]) ? "On" : "Off";
    if (id == RW_BTL + 5) return "A: do";
    if (id >= RW_MER && id < RW_MER + 2) return pm_dbgg_mer_value(id - RW_MER);
    if (id == RW_POS) return pm_cheat_get(PM_CHEAT_SPEED) ? "On" : "Off";
    if (id == RW_POS + 1 || id == RW_POS + 2) return pm_dbgg_pos_value(id - RW_POS);
    if (id >= RW_TEXF && id < RW_TEXF + 2) return pm_texf_value(id - RW_TEXF);
    if (id == RW_CURP) return pm_dbgg_curpartner_value();
    if (folder_row(id, &g) >= 0) return folder_row(id, &g) == 0 ? "A: all" : pm_dbgg_item_has(g, pm_dbgg_item_id(g, folder_row(id, &g) - 1)) ? "On" : "Off";
    if (id >= RW_WMAP) { /* a map row shows its entry and the entry count */
        static char eb[16];
        int k = pm_warp_area_map(sub_area, id - RW_WMAP);
        snprintf(eb, sizeof eb, "< %d of %d >", wmap_entry(k), pm_warp_map_entries(k));
        return eb;
    }
    if (id >= RW_SUB) return pm_warp_top_preset(id - RW_SUB) >= 0 ? pm_warp_preset_map(pm_warp_top_preset(id - RW_SUB)) : "A: open"; /* a preset shows its map, an area row opens */
    if (id == RW_PROF) return prof_label[prof_row];
    if (id >= RW_BOSS) return "A: fight";
    if (id >= RW_GIVE) {
        static char gb[16][16];
        char* b = gb[id - RW_GIVE];
        if (id >= RW_STAT) snprintf(b, 16, "%d", pm_dbgg_stat_get(id - RW_STAT));
        else { int h, t; pm_dbgg_count(id - RW_GIVE, &h, &t); snprintf(b, 16, "%d/%d", h, t); }
        return b;
    }
    if (id == RW_DBG + 6 && pm_opt.fixedseed != seed_boot) return pm_opt.fixedseed ? "On at restart" : "Off at restart";
    if (id >= RW_DBG) return pm_options_get(id - RW_DBG + 2) ? "On" : "Off"; /* debug rows are option rows 2 to 12 */
    if (id >= RW_MAP) return pm_n64_name(pm_map[id - RW_MAP]);
    switch (id) {
        case RW_WIDE: return res_name();
        case RW_FPS: return pm_fps_name(pm_opt.fps60);
        case RW_GFPS: return pm_opt.game_fps == PM_GAME_FPS_PAL ? "25 fps" : "30 fps";
        case RW_DFPS: return pm_opt.disp_fps == PM_DISP_FPS_PAL ? "50 fps" : "60 fps";
        case RW_DPAD: return pm_dpad_mode_name();
        case RW_ESC: return esc_label[pm_opt.esc_mode];
        case RW_CULLOFF: return pm_cpu_cull ? "On" : "Off"; /* CULL4, FLK9 */
        case RW_CULLNONE: return pm_cull_none ? "On" : "Off"; /* CULL5 */
        case RW_CLIPUSER: return pm_clip_name(pm_clip_mode); /* CULL7 */
        case RW_DZPAD: case RW_DZCS: case RW_RDELAY: case RW_RRATE: {
            static char nb[4][12];
            char* b = nb[id - RW_DZPAD];
            snprintf(b, 12, id == RW_DZPAD ? "%d%%" : id == RW_DZCS ? "%d%%" : "%d ms", id == RW_DZPAD ? pm_opt.dz_pad : id == RW_DZCS ? pm_opt.dz_cs : id == RW_RDELAY ? pm_opt.rep_delay : pm_opt.rep_rate);
            return b;
        }
        case RW_EXIT: case RW_TITLE: case RW_CLOSE: return armed_id == id ? "Press A again" : NULL;
        case RW_WARPAREA: case RW_BOSSFOLDER: return "A: open";
        default: return NULL;
    }
}
int pm_optui_act(int tab, int row, int mode);
/* PT01c: left (dir < 0) or right (dir > 0) on a row. A prefix row with more than one map walks its members with wrap. */
static void pm_fps_row(int id) { /* R2d: the speed rows cycle 25|30 and 50|60; the step schedule and the display pace follow at the next step */
    if (id == RW_GFPS) { pm_opt.game_fps = pm_game_fps_next(pm_opt.game_fps); pm_log("options: game_fps %d", pm_opt.game_fps); }
    else { pm_opt.disp_fps = pm_disp_fps_next(pm_opt.disp_fps); pm_log("options: disp_fps %d", pm_opt.disp_fps); }
    pm_options_touch();
}
int pm_optui_step(int tab, int row, int dir, int mode) {
    int id = row_id(tab, row, mode), g;
    if (tab == PM_OPT_SUB && sub_kind == 15) { /* STORYMENU: the two step rows of the chapter list */
        if (sub_area < 0 && (row == 11 || row == 12)) { pm_sp_step(row == 11 ? -1 : 1); return 1; }
        return 0;
    }
    if (id == RW_STORYF || id == RW_SETUPF) return 0;
    if (id >= RW_SUB && id < RW_WMAP) return 0; /* MENUWARP: the Warp area rows (presets, areas) have no value: left or right is the parent skip of 6 rows (pm_menu_hold) */
    if (id >= RW_LOG && id < RW_LOG + 5) { /* LOG5: left or right flips Logging, or steps a level (Off, Error .. Debug, wrap) */
        if (id == RW_LOG + 4) { prof_disk_set(!pm_opt.prof_disk); return 1; }
        if (id == RW_LOG) { log_on_set(!pm_opt.log); return 1; }
        if (!pm_opt.log) return 0;
        log_level_set(id, lvl_step(*log_field(id), dir));
        return 1;
    }
    if (id >= RW_SPAWN && id < RW_SPAWN + 200) return 0; /* CH5: one A spawns one item */
    if (id == RW_BATTLESF || (id >= RW_BTLAREA && id < RW_BTLROW + 1000)) return 0; /* BT2: no value */
    if (id == RW_MOON) { pm_cheat_moon_set(!pm_cheat_moon_get()); return 1; } /* CH6: left or right flips it */
    if (id == RW_FADV) { pm_fa_set(!pm_fa_get()); return 1; } /* FADV: flips */
    if (id >= RW_EQ && id < RW_EQ + 3) { pm_dbgg_eq_step(id - RW_EQ, dir); return 1; } /* PROFILE: value rows step, the action commands row flips */
    if (id >= RW_SPW && id < RW_SPW + 3) { pm_dbgg_spw_step(id - RW_SPW, dir); return 1; }
    if (id == RW_INV) { pm_dbgg_inv_step(dir); return 1; }
    if (id >= RW_BTL && id < RW_BTL + 5) { pm_cheat_set(btl_cheat[id - RW_BTL], !pm_cheat_get(btl_cheat[id - RW_BTL])); return 1; }
    if (id >= RW_MER && id < RW_MER + 2) { pm_dbgg_mer_step(id - RW_MER, dir); return 1; }
    if (id == RW_POS) { pm_cheat_set(PM_CHEAT_SPEED, !pm_cheat_get(PM_CHEAT_SPEED)); return 1; }
    if (id >= RW_TEXF && id < RW_TEXF + 2) { pm_texf_step(id - RW_TEXF, dir); return 1; } /* TEXF: left or right cycles or flips */
    if (id == RW_CURP) { pm_dbgg_curpartner_step(dir); return 1; }
    if (id == RW_INV + 1 || id == RW_BTL + 5 || id == RW_POS + 1 || id == RW_POS + 2) return 0; /* act only */
    if (id > RW_PART && id <= RW_PART + 11) return pm_dbgg_partner_level(id - RW_PART, dir); /* CH4: left and right change the level of an enabled partner */
    if (id == RW_CSTATS || id == RW_CBADGES || id == RW_CKEYS || fold_index(id) >= 0 || folder_row(id, &g) >= 0) return 0;
    if (id == RW_GFPS || id == RW_DFPS) { pm_fps_row(id); return 1; } /* R2d */
    if (id == RW_ESC) { pm_opt.esc_mode = pm_esc_next(pm_opt.esc_mode, dir); pm_options_touch(); pm_log("options: escmode %s", esc_name[pm_opt.esc_mode]); return 1; } /* ESCAPE2 */
    if (id == RW_CULLOFF) { pm_cpu_cull = !pm_cpu_cull; pm_log("options: cpu cull %s", pm_cpu_cull ? "on" : "off"); return 1; } /* CULL4, FLK9: not saved */
    if (id == RW_CULLNONE) { pm_cull_none = !pm_cull_none; pm_log("options: gpu cull none %s", pm_cull_none ? "on" : "off"); return 1; } /* CULL5: not saved */
    if (id == RW_CLIPUSER) { pm_clip_mode = (pm_clip_mode + (dir > 0 ? 1 : PM_CLIP_NSTATES - 1)) % PM_CLIP_NSTATES; pm_gpu_clip_changed(); pm_log("options: gpu user clip %s", pm_clip_name(pm_clip_mode)); return 1; } /* CULL7: not saved */
    if (id == RW_FPS || id == RW_WIDE || id == RW_DPAD || (id >= RW_MAP && id < RW_MAP + PM_NIN) || (id >= RW_DBG && id < RW_DBG + 11)) { /* LAYOUT: left or right flips or cycles a value row like A */
        pm_optui_act(tab, row, mode);
        return 1;
    }
    if (id >= RW_WMAP) { /* MN6 rest: left and right move the entry of the map (wrap). RAM only (PT32): no pm_options_touch */
        int k = pm_warp_area_map(sub_area, id - RW_WMAP), n = pm_warp_map_entries(k);
        pm_warp_entry_set(k, ((wmap_entry(k) + dir) % n + n) % n);
        return 1;
    }
    if (id == RW_PROF) { prof_set((prof_row + (dir > 0 ? 1 : 2)) % 3); return 1; } /* PROFROW: left and right cycle off, prof, phase */
    if (id == RW_STAT + 3) return 0; /* Level: read only (computed from the stats) */
    if (id >= RW_STAT) { pm_dbgg_stat_step(id - RW_STAT, dir); return 1; } /* PT67c: live, not saved */
    if (id >= RW_DZPAD && id <= RW_RRATE) { /* PT61, PT60: a number row. Left and right step it, A steps up and wraps. */
        static const struct { int lo, hi, st; } rg[4] = { { 0, 50, 5 }, { 0, 50, 5 }, { 200, 1000, 100 }, { 50, 500, 50 } };
        int* f = id == RW_DZPAD ? &pm_opt.dz_pad : id == RW_DZCS ? &pm_opt.dz_cs : id == RW_RDELAY ? &pm_opt.rep_delay : &pm_opt.rep_rate;
        int k = id - RW_DZPAD, v = *f + dir * rg[k].st;
        if (dir > 0 && *f >= rg[k].hi) v = rg[k].lo; /* wrap with A, stop at the end with right? both wrap */
        if (dir < 0 && *f <= rg[k].lo) v = rg[k].hi;
        if (v < rg[k].lo) v = rg[k].lo;
        if (v > rg[k].hi) v = rg[k].hi;
        *f = v;
        pm_options_touch();
        return 1;
    }
    return 0;
}
/* result: 0 nothing more, 1 close the panel (Back), 3 exit to Homebrew (second press),
 * 4 return to the title, 5 warp started (close the menu), 6 open the Warp area submenu */
int pm_optui_act(int tab, int row, int mode) {
    int id, g = 1;
    if (tab == PM_OPT_SUB && warp_warn) return 0; /* the warning page: the panel handles B and A */
    id = row_id(tab, row, mode);
    if (id != armed_id) armed_id = 0;
    if (tab == PM_OPT_SUB && sub_kind == 15) return story_act(row); /* STORYMENU */
    if (id == RW_STORYF) { sub_kind = 15; sub_area = -1; sub_parent = -1; return 6; } /* STORYMENU: the Story progress folder */
    if (id >= RW_LOG && id < RW_LOG + 5) { /* LOG5: A flips Logging, or cycles a level while logging is on */
        if (id == RW_LOG + 4) prof_disk_set(!pm_opt.prof_disk);
        else if (id == RW_LOG) log_on_set(!pm_opt.log);
        else if (pm_opt.log) log_level_set(id, lvl_step(*log_field(id), 1));
        return 0;
    }
    if (id == RW_CSTATS) { sub_kind = 2; sub_area = -1; return 6; } /* CH1: the Set Stats folder */
    if (id == RW_CBADGES) { sub_kind = 3; sub_area = -1; return 6; } /* CH2: the Badges folder */
    if (id == RW_CKEYS) { sub_kind = 4; sub_area = -1; return 6; } /* CH3: the Key items folder */
    if (id >= RW_SPAWN && id < RW_SPAWN + 200) { pm_dbgg_spawn(pm_dbgg_spawn_id(id - RW_SPAWN)); return 0; } /* CH5 */
    if (id == RW_BATTLESF) { sub_parent = tab == PM_OPT_SUB ? sub_kind : -1; sub_kind = 12; sub_area = -1; return 6; } /* BT2: Battles folder (Boss and Battles row 1) */
    if (id >= RW_BTLAREA && id < RW_BTLAREA + 100) { bt_row = id - RW_BTLAREA; sub_kind = 13; sub_area = bt_row; return 6; } /* BT2: an area page (formations) */
    if (id >= RW_BTLROW && id < RW_BTLROW + 1000) return pm_battle_launch(id - RW_BTLROW) ? 5 : 0; /* BT2: queued, the menu closes */
    if (id == RW_MOON) { pm_cheat_moon_set(!pm_cheat_moon_get()); return 0; } /* CH6 */
    if (id == RW_FADV) { pm_fa_set(!pm_fa_get()); return 0; } /* FADV */
    if (id >= RW_EQ && id < RW_EQ + 3) { pm_dbgg_eq_step(id - RW_EQ, 1); return 0; } /* PROFILE: A steps up, the action commands row flips */
    if (id >= RW_SPW && id < RW_SPW + 3) { pm_dbgg_spw_step(id - RW_SPW, 1); return 0; }
    if (id == RW_INV) { pm_dbgg_inv_step(1); return 0; }
    if (id == RW_INV + 1) { pm_dbgg_inv_fill(); return 0; }
    if (id >= RW_BTL && id < RW_BTL + 5) { pm_cheat_set(btl_cheat[id - RW_BTL], !pm_cheat_get(btl_cheat[id - RW_BTL])); return 0; }
    if (id == RW_BTL + 5) { pm_dbgg_instant_win(); return 0; }
    if (id >= RW_MER && id < RW_MER + 2) { pm_dbgg_mer_step(id - RW_MER, 1); return 0; }
    if (id == RW_POS) { pm_cheat_set(PM_CHEAT_SPEED, !pm_cheat_get(PM_CHEAT_SPEED)); return 0; }
    if (id == RW_POS + 1) { pm_dbgg_pos_save(); return 0; }
    if (id == RW_POS + 2) { pm_dbgg_pos_load(); return 0; }
    if (id >= RW_TEXF && id < RW_TEXF + 2) { pm_texf_step(id - RW_TEXF, 1); return 0; } /* TEXF */
    if (id == RW_CURP) { pm_dbgg_curpartner_step(1); return 0; }
    if (id > RW_PART && id <= RW_PART + 11) { /* CH4: A turns the partner on or off */
        pm_dbgg_partner_set(id - RW_PART, !pm_dbgg_partner_on(id - RW_PART));
        return 0;
    }
    if (fold_index(id) >= 0) { /* LAYOUT: a folder row opens its page (nested when opened from a folder) */
        sub_parent = tab == PM_OPT_SUB ? sub_kind : -1;
        sub_kind = fold_tab[fold_index(id)].kind; sub_area = -1;
        return 6;
    }
    if (folder_row(id, &g) >= 0) { /* CH2, CH3: row 0 Toggle all, else one item on or off */
        int k = folder_row(id, &g), item;
        if (k == 0) pm_dbgg_toggle_all(g);
        else { item = pm_dbgg_item_id(g, k - 1); pm_dbgg_item_set(g, item, !pm_dbgg_item_has(g, item)); }
        return 0;
    }
    if (id >= RW_WMAP) { /* MN6 rest: A warps to the map of this row at its entry (the warp memory is the last one warped) */
        int j = id - RW_WMAP, k = pm_warp_area_map(sub_area, j);
        if (!pm_warp_live(pm_warp_preset_count() + 1 + k, wmap_entry(k))) return 0;
        warp_mem_area = sub_area; warp_mem_row = j;
        return 5;
    }
    if (id >= RW_SUB) { /* PT01c: A warps to the shown preset at entry 0; an area row opens its page (MN6 rest) */
        int r = id - RW_SUB, pi = pm_warp_top_preset(r);
        if (pi >= 0) return pm_warp_live(pi + 1, 0) ? 5 : 0;
        sub_area = pm_warp_top_area(r);
        return 8;
    }
    if (id == RW_PROF) { prof_set((prof_row + 1) % 3); return 0; } /* PROFROW: A cycles */
    if (id >= RW_BOSS) return pm_boss_launch(id - RW_BOSS) ? 5 : 0; /* 5: started, the menu closes */
    if (id == RW_STAT + 3) return 0; /* Level: read only */
    if (id >= RW_STAT) { pm_dbgg_stat_step(id - RW_STAT, 1); return 0; }
    if (id >= RW_GIVE) { pm_dbgg_give(id - RW_GIVE); pm_log("options: debug give %d", id - RW_GIVE); return 0; }
    if (id >= RW_DBG) { pm_options_flip(id - RW_DBG + 2); return 0; } /* debug rows are option rows 2 to 12 */
    if (id >= RW_MAP) {
        int i = id - RW_MAP;
        pm_map[i] = pm_n64_next(pm_map[i]); pm_options_touch(); pm_log("options: map %s = %s", pm_in_name[i], pm_n64_name(pm_map[i]));
        return 0;
    }
    switch (id) {
        case RW_BACK: return 1;
        case RW_FPS: pm_options_flip(0); return 0;
        case RW_GFPS: case RW_DFPS: pm_fps_row(id); return 0; /* R2d */
        case RW_WIDE: pm_options_flip(1); return 0;
        case RW_DPAD: pm_dpad_mode_next(); return 0;
        case RW_ESC: pm_optui_step(tab, row, 1, mode); return 0; /* ESCAPE2 */
        case RW_CULLOFF: pm_optui_step(tab, row, 1, mode); return 0; /* CULL4, FLK9 */
        case RW_CULLNONE: pm_optui_step(tab, row, 1, mode); return 0; /* CULL5 */
        case RW_CLIPUSER: pm_optui_step(tab, row, 1, mode); return 0; /* CULL7 */
        case RW_RESET: pm_map_reset(); pm_options_touch(); pm_log("options: controls reset"); return 0;
        case RW_SETUPF: /* SETUP6: the force file; pm_shape_boot_run runs the setup and removes it after a finished setup */
            if (pm_setup_force_set(PM_FORCE_PATH)) pm_log_w("options: first-time setup not set (the force file cannot be made)");
            else pm_log("options: first-time setup set for next boot");
            return 0;
        case RW_TITLE:
            if (armed_id != RW_TITLE) { armed_id = RW_TITLE; return 0; }
            armed_id = 0;
            return 4;
        case RW_CLOSE: /* MN3b: first A arms, second A closes the game to the HOME Menu (pm_options_ui.c) */
            if (armed_id != RW_CLOSE) { armed_id = RW_CLOSE; return 0; }
            armed_id = 0;
            return 7;
        case RW_EXIT:
            if (armed_id != RW_EXIT) { armed_id = RW_EXIT; pm_log("menu: exit armed, press A again"); return 0; }
            armed_id = 0;
            return 3;
        case RW_WARPAREA: sub_kind = 0; sub_area = -1; warp_warn = !warp_seen; warp_seen = 1; pm_log("menu: warp warning %s", warp_warn ? "shown" : "skipped (seen)"); return 6; /* the menu opens the submenu (PM_OPT_SUB) */
        case RW_BOSSFOLDER: sub_parent = tab == PM_OPT_SUB ? sub_kind : -1; sub_kind = 1; sub_area = -1; return 6; /* MN4: the Boss page (PM_OPT_SUB, Boss rows); LAYOUT: from Boss and Battles */
        case RW_DZPAD: case RW_DZCS: case RW_RDELAY: case RW_RRATE: pm_optui_step(tab, row, 1, mode); return 0;
    }
    return 0;
}
