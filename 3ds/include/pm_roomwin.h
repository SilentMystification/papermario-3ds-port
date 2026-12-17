#ifndef PM_ROOMWIN_H
#define PM_ROOMWIN_H
/* WINDOWS: room windows. In a room the sky is plain, the glass panes of a window texture write depth only, and a black fill
 * covers the pixels that kept the clear depth. Pure helpers (host test 3ds/tests/host.d/roomwin.sh). */
#include <stdint.h>

/* 1 when the background pass is in room mode: shroud lerp only (flags 2), world context, a sky texture. */
int pm_roomwin_on(int flags, int context, int bgtex);
/* Palette index of the glass of a window texture, -1 when the texture has no glass. */
int pm_roomwin_glass(const char* tex);
/* src: n palette entries as stored (big-endian RGBA5551, alpha = bit 0 of the value = low bit of the second byte).
 * frame_only: src with the alpha of entry glass cleared. glass_only: every alpha cleared except the glass entry (set). Colour bits stay. */
void pm_roomwin_pal(const uint16_t* src, int n, int glass, uint16_t* frame_only, uint16_t* glass_only);

extern int pm_roomwin_a;    /* fill alpha of this frame (0 = no fill), set by the background pass */
extern int pm_roomwin_pane; /* 1 while a pane task draws its model */
#endif
