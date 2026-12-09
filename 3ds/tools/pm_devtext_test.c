/* DEVSTATE: host test of pm_devtext.h (the ctrdev line and the bottom screen rows). Run by 3ds/tests/host.d/devstate.sh. */
#include <stdio.h>
#include <string.h>
#include "pm_devtext.h"

#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static int text_ok(const char* t, int len) {
    return len == (int)strlen(t) && len <= PM_BOT_LINE_COLS && strchr(t, '\n') == NULL;
}

int main(void) {
    char t[40];
    int len;
    uint32_t ip = 192u | 168u << 8 | 8u << 16 | 221u << 24; /* 192.168.8.221, the octets in inet_ntoa order */

    len = pm_dev_text(t, sizeof t, PM_DEV_LISTENING, 0, ip, 5050);
    CHECK(!strcmp(t, "ctrdev running on 192.168.8.221:5050"));
    CHECK(text_ok(t, len));
    len = pm_dev_text(t, sizeof t, PM_DEV_LISTENING, 0, ip, 5051);
    CHECK(!strcmp(t, "ctrdev running on 192.168.8.221:5051"));
    len = pm_dev_text(t, sizeof t, PM_DEV_OFF_SWITCH, 0, 0, 5050);
    CHECK(!strcmp(t, "ctrdev down: off (switch)"));
    CHECK(text_ok(t, len));
    len = pm_dev_text(t, sizeof t, PM_DEV_START_FAIL, 0xc8a04c10u, 0, 5050);
    CHECK(!strcmp(t, "ctrdev down: failed c8a04c10"));
    CHECK(text_ok(t, len));
    len = pm_dev_text(t, sizeof t, PM_DEV_NO_NET, 0, 0, 5050);
    CHECK(!strcmp(t, "ctrdev down: no network"));
    CHECK(text_ok(t, len));

    /* the state: a running server without an address (0 or -1) is no network; a server that did not start stays as it is */
    CHECK(pm_dev_state(PM_DEV_LISTENING, ip) == PM_DEV_LISTENING);
    CHECK(pm_dev_state(PM_DEV_LISTENING, 0u) == PM_DEV_NO_NET);
    CHECK(pm_dev_state(PM_DEV_LISTENING, 0xffffffffu) == PM_DEV_NO_NET);
    CHECK(pm_dev_state(PM_DEV_OFF_SWITCH, 0u) == PM_DEV_OFF_SWITCH);
    CHECK(pm_dev_state(PM_DEV_START_FAIL, 0u) == PM_DEV_START_FAIL);

    /* the rows: log window = PM_BOT_SEP_ROW - LOG_TOP, LOG_TOP = 10 + HUD_X (HUD_X 0 to 3); 16 - HUD_X log rows before the separator */
    for (int hud_x = 0; hud_x <= 3; hud_x++) {
        int top = PM_BOT_LOG_TOP_BASE + hud_x;
        int rows = PM_BOT_SEP_ROW - top;
        CHECK(rows == 16 - hud_x);
        CHECK(top + rows - 1 == PM_BOT_SEP_ROW - 1);
    }
    CHECK(PM_BOT_MAP_ROW == PM_BOT_SEP_ROW + 1);
    CHECK(PM_BOT_SYS_ROW == PM_BOT_SEP_ROW + 2);
    CHECK(PM_BOT_DEV_ROW == PM_BOT_SEP_ROW + 3);
    CHECK(PM_BOT_LAST_ROW == PM_BOT_DEV_ROW + 1);
    CHECK(PM_BOT_LAST_ROW == 30);
    printf("devstate OK ctrdev row %d\n", PM_BOT_DEV_ROW);
    return 0;
}
