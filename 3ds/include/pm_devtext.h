/* DEVSTATE: the ctrdev state line and the bottom screen rows. Pure: no 3DS calls, host-tested (3ds/tools/pm_devtext_test.c).
 * The bottom screen is 30 rows (ANSI 1 to 30). The log window ends above the separator; the separator, the footer (map, system)
 * and the ctrdev line are fixed rows at the bottom. Row 30 stays blank. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define PM_BOT_LOG_TOP_BASE 10 /* first log row without HUD rows (LOG_TOP = 10 + HUD_X) */
#define PM_BOT_SEP_ROW 26      /* separator row (was 27): the log window ends on row 25 */
#define PM_BOT_MAP_ROW 27      /* footer map row (was 28) */
#define PM_BOT_SYS_ROW 28      /* footer system row (was 29) */
#define PM_BOT_DEV_ROW 29      /* ctrdev line: the new last text row */
#define PM_BOT_LAST_ROW 30     /* blank */
#define PM_BOT_LINE_COLS 39    /* a bottom screen row holds 39 columns (a 40th wraps) */

/* The server states. OFF_SWITCH: devupdate=off (or a release build). START_FAIL: devupdate_start returned rc. LISTENING: the
 * server runs and gethostid gives an address. NO_NET: the server runs, gethostid is 0 or -1. */
enum { PM_DEV_OFF_SWITCH = 1, PM_DEV_START_FAIL, PM_DEV_LISTENING, PM_DEV_NO_NET };

/* The state the screen and the log show: a running server without an address is NO_NET. ip is gethostid(). */
static inline int pm_dev_state(int base, uint32_t ip) {
    if (base != PM_DEV_LISTENING) return base;
    return ip == 0u || ip == 0xffffffffu ? PM_DEV_NO_NET : PM_DEV_LISTENING;
}

/* The one line for a state (no newline, at most PM_BOT_LINE_COLS columns). rc: the devupdate_start result (START_FAIL).
 * ip: gethostid() (LISTENING, the octets in the order inet_ntoa prints them). port: the server port. Returns the length. */
static inline int pm_dev_text(char* out, size_t n, int st, uint32_t rc, uint32_t ip, unsigned port) {
    if (st == PM_DEV_LISTENING)
        return snprintf(out, n, "ctrdev running on %u.%u.%u.%u:%u", (unsigned)(ip & 255u), (unsigned)(ip >> 8 & 255u),
                        (unsigned)(ip >> 16 & 255u), (unsigned)(ip >> 24), port);
    if (st == PM_DEV_START_FAIL) return snprintf(out, n, "ctrdev down: failed %08x", (unsigned)rc);
    if (st == PM_DEV_NO_NET) return snprintf(out, n, "ctrdev down: no network");
    return snprintf(out, n, "ctrdev down: off (switch)");
}
