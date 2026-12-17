/* MENUMEM host test of the Select menu state machine (pm_options_ui.c). The real menu file is included (MENU_SRC), the game side
 * (pm_optui_* of pm_options.c, the log, the draw) is a small fake model of the Debug tab with the Warp area list (kind 0, areas
 * from row 2) and the Logging page (kind 14). Steps: open, enter a submenu, move, Select closes to the parent tab with the
 * cursor on the entry, reopen, enter again restores the last row, area page memory, B back, Logging entry. Prints "menumem OK"
 * or "menumem FAIL <step>". */
#ifndef MENU_SRC
#define MENU_SRC "3ds/src/pm_options_ui.c"
#endif
#include <stdio.h>
#include MENU_SRC

/* fake game side */
static int fk_kind = 0, fk_area = -1;
volatile int pm_upd_claim;
void pm_log(const char* fmt, ...) { (void)fmt; }
void pm_log_w(const char* fmt, ...) { (void)fmt; }
void pm_log_d(const char* fmt, ...) { (void)fmt; }
void pm_gpu_menu_draw(const char* text) { (void)text; }
void pm_gpu_shot_bottom(const char* name) { (void)name; }
int pm_debug_has(const char* word) { (void)word; return 0; }
int pm_log_sinkslow(void) { return 0; }
unsigned pm_log_late_con(void) { return 0; }
void pm_options_close(void) { }
void pm_title_return(void) { }
int pm_cheat_dirty(void) { return 0; }
int pm_cheat_save(void) { return 0; }
int pm_cheat_slot(void) { return 0; }
int pm_repeat(PmRepeat* r, int dir, int tps) { (void)r; (void)tps; return dir != 0; }
int aptClearChainloader(void) { return 0; }
void svcSleepThread(s64 ns) { (void)ns; }
int pm_optui_rows(int t, int mode) {
    (void)mode;
    if (t == 2) return 4;
    if (t == PM_OPT_SUB) return fk_kind == 14 ? 3 : fk_kind == 0 ? (fk_area < 0 ? 5 : 3) : 1;
    return 2;
}
const char* pm_optui_value(int t, int row, int mode) { (void)t; (void)row; (void)mode; return NULL; }
const char* pm_optui_label(int t, int row, int mode) { (void)t; (void)row; (void)mode; return "row"; }
int pm_optui_alert(int t, int row, int mode) { (void)t; (void)row; (void)mode; return 0; }
int pm_optui_red(int t, int row) { (void)t; (void)row; return 0; }
int pm_optui_grey(int t, int row) { (void)t; (void)row; return 0; }
int pm_optui_readonly(int t, int row) { (void)t; (void)row; return 0; }
int pm_optui_step(int t, int row, int dir, int mode) { (void)t; (void)row; (void)dir; (void)mode; return 0; }
void pm_optui_disarm(void) { }
int pm_optui_warn(void) { return 0; }
void pm_optui_warn_confirm(void) { }
int pm_optui_sub_restore(void) { return 0; }
int pm_optui_sub_enter(void) { return 0; }
int pm_optui_sub_level(void) { return fk_area >= 0 ? 2 : 1; }
int pm_optui_sub_kind(void) { return fk_kind; }
const char* pm_optui_sub_name(void) { return "Warp area"; }
int pm_optui_sub_key(void) { return fk_kind * 130 + fk_area + 1; }
int pm_optui_act(int t, int row, int mode) {
    (void)mode;
    if (t == 2) {
        if (row == 1) { fk_kind = 0; fk_area = -1; return 6; } /* Warp area */
        if (row == 2) { fk_kind = 14; fk_area = -1; return 6; } /* Logging */
        return 0;
    }
    if (t == PM_OPT_SUB && fk_kind == 0 && fk_area < 0 && row >= 2) { fk_area = row; return 8; } /* an area page */
    return 0;
}
int pm_optui_sub_pop(int row) {
    int a = fk_area;
    (void)row;
    if (fk_kind == 0 && a >= 0) { fk_area = -1; return a; }
    return -1;
}

static int fails = 0;
#define CHECK(c, what) do { if (!(c)) { printf("menumem FAIL %s (tab %d home %d sel %d open %d)\n", what, tab, home_tab, sel[PM_OPT_SUB], pm_menu_open); return 1; } } while (0)

int main(void) {
    (void)fails;
    pm_menu_set(1);
    pm_menu_key(KEY_R); pm_menu_key(KEY_R); /* General, Controls, Debug */
    CHECK(tab == 2, "parent tab is Debug");
    pm_menu_hold(0, 1);
    CHECK(sel[2] == 1, "cursor on Warp area");
    pm_menu_key(KEY_A); /* enter the Warp area folder */
    CHECK(tab == PM_OPT_SUB && home_tab == 2, "entered the folder");
    CHECK(sel[PM_OPT_SUB] == 0, "first entry is row 0");
    pm_menu_hold(0, 1); pm_menu_hold(0, 1);
    CHECK(sel[PM_OPT_SUB] == 2, "moved to row 2 in the folder");
    pm_menu_key(KEY_SELECT); /* Select closes from inside the folder */
    CHECK(pm_menu_open == 0, "menu closed");
    CHECK(tab == 2, "close lands on the parent tab");
    CHECK(sel[2] == 1, "parent cursor stays on the Warp area entry");
    pm_menu_set(1);
    CHECK(pm_menu_open == 1 && tab == 2 && sel[2] == 1, "reopen on the parent tab, cursor on the entry");
    pm_menu_key(KEY_A); /* enter again: the last row of the folder comes back */
    CHECK(tab == PM_OPT_SUB && sel[PM_OPT_SUB] == 2, "entering again restores row 2");
    pm_menu_key(KEY_A); /* row 2 is an area page */
    CHECK(fk_area == 2 && sel[PM_OPT_SUB] == 0, "area page entered at row 0");
    pm_menu_hold(0, 1);
    pm_menu_key(KEY_B); /* back to the area list, row 1 of the area page is remembered */
    CHECK(fk_area == -1 && tab == PM_OPT_SUB && sel[PM_OPT_SUB] == 2, "B back to the list, row 2 kept");
    pm_menu_key(KEY_A); /* area 2 again: its own memory (row 1) comes back */
    CHECK(fk_area == 2 && sel[PM_OPT_SUB] == 1, "area page restores its own row 1");
    pm_menu_key(KEY_B);
    pm_menu_key(KEY_B); /* depth 0: the parent tab, cursor on the entry */
    CHECK(tab == 2 && sel[2] == 1, "B from the list goes to the parent tab");
    pm_menu_hold(0, 1);
    CHECK(sel[2] == 2, "cursor on Logging");
    pm_menu_key(KEY_A);
    CHECK(tab == PM_OPT_SUB && fk_kind == 14, "Logging page entered");
    pm_menu_key(KEY_SELECT);
    CHECK(pm_menu_open == 0 && tab == 2 && sel[2] == 2, "Select from Logging lands on the Logging entry");
    /* MENUMEM byte table: a row above 254 saturates (stored 255), it never wraps to a small row */
    tab = PM_OPT_SUB; sel[PM_OPT_SUB] = 300; sub_mem_save();
    CHECK(sub_mem[pm_optui_sub_key()] == 255, "row 300 saturates to 255");
    sel[PM_OPT_SUB] = 254; sub_mem_save();
    CHECK(sub_mem[pm_optui_sub_key()] == 255, "row 254 stored as 255 (row +1)");
    sel[PM_OPT_SUB] = 3; sub_mem_save();
    CHECK(sub_mem[pm_optui_sub_key()] == 4, "row 3 stored as 4");
    tab = 2;
    printf("menumem OK parent tab and entry kept on close, submenu rows restored, row memory saturates\n");
    return 0;
}
