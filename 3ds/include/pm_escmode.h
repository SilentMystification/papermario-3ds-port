/* ESCRESTART: the START+SELECT modes (options.ini escmode, Options row START+SELECT). Pure: no 3DS calls, host-tested (3ds/tools/pm_escmode_test.c).
 *  0 Homebrew Menu (the loop ends, main returns).
 *  1 Quit: the close goes to the HOME Menu (chainloader cleared first).
 *  2 HOME Menu: suspend, the game goes on.
 *  3 Restart game: the clean exit of mode 1, then the next launch is this title with the devupdate switch word (pm_main.c
 *    pm_restart_self). Dev builds only (PM_DEVKIT): the relaunch needs the ctr-devkit library. A release build has 3 modes.
 * Dev builds default to mode 3 (a launch with no saved escmode). */
#pragma once
#define PM_ESC_HBMENU 0
#define PM_ESC_QUIT 1
#define PM_ESC_HOME 2
#define PM_ESC_RESTART 3
#ifdef PM_DEVKIT
#define PM_ESC_COUNT 4
#define PM_ESC_DEFAULT PM_ESC_RESTART
#else
#define PM_ESC_COUNT 3
#define PM_ESC_DEFAULT PM_ESC_HBMENU
#endif
/* The action the game loop runs for a mode (pm_wdog.c pm_esc_take). */
enum { PM_ESCA_EXIT, PM_ESCA_QUIT, PM_ESCA_HOME, PM_ESCA_RESTART };
static inline int pm_esc_action(int m) {
    return m == PM_ESC_RESTART ? PM_ESCA_RESTART : m == PM_ESC_HOME ? PM_ESCA_HOME : m == PM_ESC_QUIT ? PM_ESCA_QUIT : PM_ESCA_EXIT;
}
/* The Options row step: dir > 0 goes to the next mode, else the previous one; the cycle wraps over PM_ESC_COUNT modes. */
static inline int pm_esc_next(int m, int dir) { return (m + (dir > 0 ? 1 : PM_ESC_COUNT - 1)) % PM_ESC_COUNT; }
