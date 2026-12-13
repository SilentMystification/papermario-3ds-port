/* hud_reuse_test.c: hud_element_set_script on a reused element must clear the script-owned format and size flags.
 * Built with src/hud_element.c and the host.d/hudreuse.sh link (unresolved symbols ignored: these scripts reach no
 * cache or ROM call). Prints "hudreuse ok N/N" or "hudreuse FAIL <check>". */
#include <stdio.h>
#include <string.h>
#include "hud_element.h"

extern HudElementList* gHudElements;

#define ID 3

static HudElementList tbl;
static HudElement el;

static s32 sCI[] = { HUD_ELEMENT_OP_SetVisible, HUD_ELEMENT_OP_SetTileSize, HUD_ELEMENT_SIZE_8x8, HUD_ELEMENT_OP_End };
static s32 sIA8[] = { HUD_ELEMENT_OP_UseIA8, HUD_ELEMENT_OP_SetTileSize, HUD_ELEMENT_SIZE_8x8, HUD_ELEMENT_OP_End };
static s32 sCustom[] = { HUD_ELEMENT_OP_SetCustomSize, 16, 16, HUD_ELEMENT_OP_End };
static s32 sPlain[] = { HUD_ELEMENT_OP_SetTileSize, HUD_ELEMENT_SIZE_8x8, HUD_ELEMENT_OP_End };

static int fails = 0;
static int checks = 0;

static void check(int cond, const char* name) {
    checks++;
    if (!cond) {
        printf("hudreuse FAIL %s\n", name);
        fails++;
    }
}

static void set(s32* script) {
    hud_element_set_script(ID, (HudScript*)script);
}

int main(void) {
    memset(&el, 0, sizeof(el));
    el.flags = HUD_ELEMENT_FLAG_INITIALIZED;
    memset(tbl, 0, sizeof(tbl));
    tbl[ID] = &el;
    gHudElements = &tbl;

    set(sCI);
    check((el.flags & HUD_ELEMENT_FLAG_FMT_CI4) && !(el.flags & HUD_ELEMENT_FLAG_FMT_IA8), "ci first sets CI4");

    el.flags |= HUD_ELEMENT_FLAG_FILTER_TEX;
    set(sIA8);
    check(!(el.flags & HUD_ELEMENT_FLAG_FMT_CI4), "ia8 reuse clears CI4");
    check((el.flags & HUD_ELEMENT_FLAG_FMT_IA8) != 0, "ia8 reuse sets IA8");
    check((el.flags & HUD_ELEMENT_FLAG_FILTER_TEX) != 0, "caller FILTER_TEX kept");

    set(sCI);
    check((el.flags & HUD_ELEMENT_FLAG_FMT_CI4) != 0, "ci reuse sets CI4");
    check(!(el.flags & HUD_ELEMENT_FLAG_FMT_IA8), "ci reuse clears IA8");

    set(sCustom);
    check((el.flags & HUD_ELEMENT_FLAG_CUSTOM_SIZE) != 0, "custom script sets CUSTOM_SIZE");

    set(sPlain);
    check(!(el.flags & HUD_ELEMENT_FLAG_CUSTOM_SIZE), "plain reuse clears CUSTOM_SIZE");
    check(!(el.flags & (HUD_ELEMENT_FLAG_FMT_CI4 | HUD_ELEMENT_FLAG_FMT_IA8)), "plain reuse has no format flag");

    el.flags |= HUD_ELEMENT_FLAG_MEMOFFSET;
    set(sPlain);
    check(!(el.flags & HUD_ELEMENT_FLAG_MEMOFFSET), "reuse clears MEMOFFSET");

    if (fails == 0) {
        printf("hudreuse ok %d/%d\n", checks, checks);
        return 0;
    }
    return 1;
}
