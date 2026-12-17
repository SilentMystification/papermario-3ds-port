#!/bin/sh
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
gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/roomwin $T/roomwin_t.c 3ds/src/pm_roomwin.c && /tmp/roomwin || exit 1
gcc -m32 -Wall -Wextra -Werror -I 3ds/include -DRW_SEED -o /tmp/roomwin_seed $T/roomwin_t.c 3ds/src/pm_roomwin.c
if /tmp/roomwin_seed > /dev/null; then echo "roomwin FAIL: the seeded fault passed"; exit 1; fi; echo "roomwin seed ok"
