#!/bin/sh
# HOSTTIER: fast
# WINDOWS: pm_roomwin.c helpers. The seed (-DRW_SEED) keeps the glass alpha in frame_only: the test must fail.
T=/tmp
cat > $T/roomwin_t.c <<'EOT'
#include <stdio.h>
#include <string.h>
#include "pm_roomwin.h"
int main(void) {
    uint8_t s[32], f[32], g[32]; int i, bad = 0;
    for (i = 0; i < 16; i++) { s[2 * i] = (uint8_t)(0x10 + i); s[2 * i + 1] = (uint8_t)(0xA0 + 2 * i + (i != 0 && i != 3)); }
    if (pm_roomwin_glass("mac_mac_window3tif") != 1) bad++;
    if (pm_roomwin_glass("mac_mac_house6tif") != -1) bad++;
    if (pm_roomwin_on(2, 0, 1) != 1) bad++;
    if (pm_roomwin_on(3, 0, 1) != 0) bad++;
    if (pm_roomwin_on(2, 1, 1) != 0) bad++;
    if (pm_roomwin_on(2, 0, 0) != 0) bad++;
    pm_roomwin_pal((const uint16_t*)s, 16, 1, (uint16_t*)f, (uint16_t*)g);
    for (i = 0; i < 16; i++) {
        if (f[2 * i] != s[2 * i] || g[2 * i] != s[2 * i]) bad++;
        if ((f[2 * i + 1] & 0xFE) != (s[2 * i + 1] & 0xFE) || (g[2 * i + 1] & 0xFE) != (s[2 * i + 1] & 0xFE)) bad++;
        if ((f[2 * i + 1] & 1) != (i == 1 ? 0 : (s[2 * i + 1] & 1))) bad++;
        if ((g[2 * i + 1] & 1) != (i == 1 ? 1 : 0)) bad++;
    }
    if (bad) { printf("roomwin FAIL %d\n", bad); return 1; }
    printf("roomwin ok\n"); return 0;
}
EOT
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/roomwin $T/roomwin_t.c 3ds/src/pm_roomwin.c && /tmp/roomwin || exit 1
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -I 3ds/include -DRW_SEED -o /tmp/roomwin_seed $T/roomwin_t.c 3ds/src/pm_roomwin.c
if /tmp/roomwin_seed > /dev/null; then echo "roomwin FAIL: the seeded fault passed"; exit 1; fi; echo "roomwin seed ok"
# WINDOWS4: room mode off leaves the recorded state of the old path. Rows: flags, context, bgtex. Room mode is off for every row but (2, 0, bgtex != 0);
# for those rows pm_roomwin_on is 0, the palette helper with no glass (index -1) returns the palette as stored (frame only) and no glass entry (glass only), and
# the fill alpha stays 0. The seed -DRW_SEED_OFF makes an outdoor sky (context 1) count as room mode: the table must fail.
cat > $T/roomwin_off.c <<'EOT'
#include <stdio.h>
#include <string.h>
#include "pm_roomwin.h"
int main(void) {
    uint16_t s[16], f[16], g[16]; int i, fl, cx, bt, bad = 0, rows = 0;
    for (i = 0; i < 16; i++) s[i] = (uint16_t)(0x1234u + 0x0F1u * (unsigned)i);
    for (fl = 0; fl < 4; fl++) for (cx = 0; cx < 3; cx++) for (bt = 0; bt < 2; bt++) {
        const int want_on = fl == 2 && cx == 0 && bt != 0;
        if (pm_roomwin_on(fl, cx, bt) != want_on) bad++;
        if (want_on) continue;
        rows++;
        pm_roomwin_pal(s, 16, -1, f, g);
        if (memcmp(f, s, sizeof s) != 0) bad++;
        for (i = 0; i < 16; i++) if (((const uint8_t*)g)[2 * i + 1] & 1) bad++; /* alpha = low bit of the second byte */
        if (pm_roomwin_glass("mac_mac_house6tif") != -1) bad++;
    }
    if (pm_roomwin_a != 0) bad++;
    if (bad) { printf("roomwin off FAIL %d\n", bad); return 1; }
    printf("roomwin off ok rows %d\n", rows); return 0;
}
EOT
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -I 3ds/include -o $T/roomwin_off $T/roomwin_off.c 3ds/src/pm_roomwin.c && $T/roomwin_off || exit 1
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -I 3ds/include -DRW_SEED_OFF -o $T/roomwin_off_seed $T/roomwin_off.c 3ds/src/pm_roomwin.c
if $T/roomwin_off_seed > /dev/null; then echo "roomwin off FAIL: the seeded fault passed"; exit 1; fi; echo "roomwin off seed ok"
