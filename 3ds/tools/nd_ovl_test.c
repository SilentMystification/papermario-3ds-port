/* BEHAVFIX host test: real game objects, the generated linker blocks and table, pm_ovl.c and pm_mapdata.c. */
#include <stdio.h>
#include <stdarg.h>
#include "common.h"
#include "ld_addrs.h"
#include "script_api/battle.h"
#include "battle/battle.h"
#include "pm_ovl.h"
#include "pm_port.h"

extern s32 battle_move_power_bounce_BaseHitChance;
extern ApiStatus battle_move_power_bounce_GetHitChance(Evt* script, s32 isInitialCall);
extern s32 battle_partner_goombario_MultibonkChance;
extern s32 gPauseCursorPosX, gPauseCursorPosY, gPauseTabsCurrentTab;
extern s8 gPauseMenuCurrentTab;
extern PartnerDMAData bPartnerDmaTable[];
extern s32 jan_02_PrevPalmTreeVisibility, flo_10_WavePhase, flo_14_FlowerPhase;

static Actor actor;
static ActorBlueprint blueprint;
Actor* get_actor(s32 id) { return &actor; }
s32 is_ability_active(s32 ability) { return 0; }
s32 rand_int(s32 max) { return 0; }
PmXf pm_xf;
void pm_log_d(const char* f, ...) {}
void pm_log_e(const char* f, ...) {}
void pm_log_w(const char* fmt, ...) { (void)fmt; }
int pm_debug_has(const char* w) { return 0; }

static int bad;
#define EQ(a, b) do { long x = (long)(a), y = (long)(b); if (x != y) { bad++; printf("ovl FAIL line %d: %ld != %ld\n", __LINE__, x, y); } } while (0)
#define LOAD(seg) pm_ovl_load(seg##_ROM_START, seg##_ROM_END)

int main(void) {
    static Evt script;
    int i;

    pm_ovl_load((void*)0x1000, (void*)0x2000); /* the first copy of the boot: takes the initial values */
    actor.actorBlueprint = &blueprint;
    blueprint.powerBounceChance = 80;

    /* Power Bounce: the chance falls with each bounce of one use of the move, and a new use starts at 200 again */
    LOAD(battle_move_power_bounce);
    for (i = 0; i < 3; i++) {
        battle_move_power_bounce_GetHitChance(&script, 1);
    }
    EQ(battle_move_power_bounce_BaseHitChance, 102);
    battle_partner_goombario_MultibonkChance = 5;
    /* the load goes through the real partner table */
    pm_ovl_load((void*)bPartnerDmaTable[PARTNER_GOOMBARIO].dmaStart, (void*)bPartnerDmaTable[PARTNER_GOOMBARIO].dmaEnd);
    EQ(battle_partner_goombario_MultibonkChance, 200);
    EQ(battle_move_power_bounce_BaseHitChance, 102); /* another overlay: no change */
    LOAD(battle_move_power_bounce);
    EQ(battle_move_power_bounce_BaseHitChance, 200);

    /* pause: .data and .bss are new (nuPiReadRomOverlay) */
    gPauseCursorPosX = 7;
    gPauseCursorPosY = 8;
    gPauseTabsCurrentTab = 3;
    gPauseMenuCurrentTab = 2;
    pm_ovl_load(pause_ROM_START, pause_ROM_END);
    EQ(gPauseCursorPosX, 160);
    EQ(gPauseCursorPosY, -120);
    EQ(gPauseTabsCurrentTab, 0);
    EQ(gPauseMenuCurrentTab, 0);

    /* maps: the palm tree flag of jan_02 and two other map statics */
    pm_mapdata_enter("jan_02");
    jan_02_PrevPalmTreeVisibility = 0;
    pm_mapdata_enter("jan_02");
    EQ(jan_02_PrevPalmTreeVisibility, 1);
    pm_mapdata_enter("flo_14");
    flo_14_FlowerPhase = 17;
    pm_mapdata_enter("flo_14");
    EQ(flo_14_FlowerPhase, 90);
    flo_10_WavePhase = 40;
    pm_mapdata_enter("flo_10");
    EQ(flo_10_WavePhase, 0);

    if (bad == 0) {
        printf("ovl ok: %d overlays, %u bytes of initial values\n", pm_ovl_rst_n, (unsigned)(pm_ovl_data1 - pm_ovl_data0));
    }
    return bad != 0;
}
