/* MOVETEST: the host stubs of mt_sim. Every other undefined function of the linked game files gets a trap from movetest.sh: a call stops the
 * test and prints the name, so no game call passes silently. */
#include "common.h"
#include "npc.h"
#include "nu/nusys.h"
#include <stdio.h>
#include <stdlib.h>

static GameStatus gameStatus;
GameStatus* gGameStatusPtr = &gameStatus;
s32 gOverrideFlags;
s32 gTimeFreezeMode;
s32 gCurrentCameraID = CAM_DEFAULT;
int pm_wide, pm_wout, pm_stretch;
float pm_eye_conv;
volatile unsigned pm_wd_evt[4];
volatile signed char pm_act_state;
PartnerStatus gPartnerStatus;
BattleStatus gBattleStatus;
HiddenPanelsData gCurrentHiddenPanels;
s32 WorldTattleInteractionID;
f32 FlowerGoalPositionX, FlowerGoalPositionY, FlowerGoalPositionZ;
Npc* wPartnerNpc;
OSContPad mt_pad;

void mt_trap(const char* name) {
    printf("movetest FAIL: the game called %s, which has no host stub\n", name);
    fflush(stdout);
    abort();
}

void pm_assert_fail(const char* statement) { printf("movetest FAIL assert %s\n", statement); exit(1); }
void pm_ptrcheck(const char* what, unsigned val, const void* caller) {}
void pm_log_w(const char* fmt, ...) {}
void pm_log_d(const char* fmt, ...) {}
void* heap_malloc(s32 size) { return calloc(1, size); }
s32 heap_free(void* ptr) { free(ptr); return 0; }
void nuContDataGet(OSContPad* pad, u32 padno) { *pad = mt_pad; }

/* The flat map: a ray that goes down hits the plane y 0. Nothing else exists. */
s32 test_ray_colliders(s32 ignoreFlags, f32 startX, f32 startY, f32 startZ, f32 dirX, f32 dirY, f32 dirZ, f32* hitX, f32* hitY, f32* hitZ,
                       f32* hitDepth, f32* nx, f32* ny, f32* nz) {
    if (dirY < 0.0f && startY >= 0.0f && (*hitDepth < 0.0f || startY <= *hitDepth)) {
        *hitX = startX;
        *hitY = 0.0f;
        *hitZ = startZ;
        *hitDepth = startY;
        *nx = 0.0f;
        *ny = 1.0f;
        *nz = 0.0f;
        return 0;
    }
    return NO_COLLIDER;
}

/* A flat shadow under the player: calculate_camera_yinterp_rate reads its rotation. */
static Shadow shadow = { .rot = { -180.0f, 0.0f, -180.0f } };
Shadow* get_shadow_by_index(s32 index) { return &shadow; }
s32 test_ray_entities(f32 startX, f32 startY, f32 startZ, f32 dirX, f32 dirY, f32 dirZ, f32* hitX, f32* hitY, f32* hitZ, f32* hitDepth,
                      f32* nx, f32* ny, f32* nz) {
    return NO_COLLIDER;
}
