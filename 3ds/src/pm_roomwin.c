/* WINDOWS: pure room window helpers (3ds/include/pm_roomwin.h). */
#include <string.h>
#include "pm_roomwin.h"

int pm_roomwin_a;

int pm_roomwin_on(int flags, int context, int bgtex) {
#ifdef RW_SEED_OFF
    if (flags == 2 && context == 1 && bgtex != 0) return 1; /* seeded fault for the room-off table: an outdoor sky counts as room mode */
#endif
    return flags == 2 && context == 0 && bgtex != 0;
}

int pm_roomwin_glass(const char* tex) {
    return tex != 0 && strncmp(tex, "mac_mac_window3tif", 32) == 0 ? 1 : -1;
}

void pm_roomwin_pal(const uint16_t* src, int n, int glass, uint16_t* frame_only, uint16_t* glass_only) {
    const uint8_t* s = (const uint8_t*)src;
    uint8_t* f = (uint8_t*)frame_only;
    uint8_t* g = (uint8_t*)glass_only;
    int i;
    for (i = 0; i < n; i++) {
        uint8_t hi = s[2 * i], lo = s[2 * i + 1];
        f[2 * i] = hi;
        g[2 * i] = hi;
#ifdef RW_SEED
        f[2 * i + 1] = lo;
#else
        f[2 * i + 1] = i == glass ? (uint8_t)(lo & ~1u) : lo;
#endif
        g[2 * i + 1] = i == glass ? (uint8_t)(lo | 1u) : (uint8_t)(lo & ~1u);
    }
}
