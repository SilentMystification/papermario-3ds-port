/* ESCRESTART host test of pm_escmode.h: the START+SELECT mode cycle and the action table. Built with -DPM_DEVKIT=1 (dev) or without (release). */
#include <stdio.h>
#include "pm_escmode.h"
int main(void) {
    printf("count %d default %d\n", PM_ESC_COUNT, PM_ESC_DEFAULT);
    printf("next %d %d %d %d\n", pm_esc_next(0, 1), pm_esc_next(2, 1), pm_esc_next(0, -1), pm_esc_next(2, -1));
    printf("action %d %d %d\n", pm_esc_action(PM_ESC_HBMENU), pm_esc_action(PM_ESC_QUIT), pm_esc_action(PM_ESC_HOME));
    printf("restart %d\n", pm_esc_action(PM_ESC_RESTART));
    return 0;
}
