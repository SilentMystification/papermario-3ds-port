/* MOVETEST: a host world that runs the real game movement code (3ds/tests/host.d/movetest.sh lists the files). One step mirrors the order of
 * step_game_loop: update_input, scripts (a real map demo input script), the enemy encounter update with the off screen freeze, update_player,
 * the enemy AI (BasicAI_Main), the camera, and the rand_int(1) of the step. The map is a flat floor at y 0 (mt_stubs.c).
 * Usage: mt_sim trace <mode 0 Native|1 Widescreen|2 Fullscreen> <boot seed> <script 0..11> <pad noise 0|1> [steps]
 *        mt_sim seeds <boot seed>
 *        mt_sim freeze <mode>
 *        mt_sim input */
#include "common.h"
#include "npc.h"
#include "camera.h"
#include "nu/nusys.h"
#include <stdio.h>
#include <stdlib.h>

extern int pm_wide, pm_wout, pm_stretch;
extern u32 gRandSeed;
extern NpcList gWorldNpcList; /* static in npc.c: the test script makes it global */
extern DisplayContext* gDisplayContext;
extern EncounterStatus gCurrentEncounter;
extern s32 gEncounterState;
extern OSContPad mt_pad;
/* every demo input script of the game, with the demo scene (state_demo.c DemoScenes) that runs it */
#define SCRIPTS(X) X(mac_00_EVS_ProvideDemoInputs, 7) X(nok_12_EVS_ProvideDemoInputs1, 0) X(isk_04_EVS_ProvideDemoInputs, 2) \
    X(tik_03_EVS_ProvideDemoInputs, 3) X(trd_09_EVS_ProvideDemoInputs, 4) X(jan_04_EVS_ProvideDemoInputs, 5) \
    X(kzn_02_EVS_ProvideDemoInputs, 8) X(nok_02_EVS_ProvideDemoInputs, 11) X(kkj_11_EVS_ProvideDemoInputs, 13) \
    X(arn_08_EVS_ProvideDemoInputs, 14) X(nok_12_EVS_ProvideDemoInputs2, 16) X(kkj_26_EVS_ProvideDemoInputs, 17)
#define DECL(name, scene) extern EvtScript name;
SCRIPTS(DECL)
#define ENTRY(name, scene) { &name, scene },
static const struct { EvtScript* script; s32 scene; } demos[] = { SCRIPTS(ENTRY) };
void state_init_demo(void);
void state_step_demo(void);
void clear_script_list(void);
Evt* start_script(EvtScript* source, s32 priority, s32 flags);
void update_scripts(void);
void clear_npcs(void);
void update_encounters_neutral(void);
void update_player(void);
void update_input(void);
void clear_input(void);
void pm_cheat_tick(void);
void pm_cheat_set(int k, int on);
void pm_cheat_moon_set(int on);
int pm_cheat_action_on(void);
API_CALLABLE(BasicAI_Main);

static DisplayContext dc;

#define NENEMY 6
static Npc npcs[NENEMY];
static Enemy enemies[NENEMY];
static Evt aiScripts[NENEMY];
static Encounter encounter;
static EnemyTerritory territories[NENEMY];
static NpcSettings npcSettings;
static MobileAISettings aiSettings;
static Bytecode aiArgs[NENEMY][2];
static s32 animList[16];

static void set_mode(int mode) {
    pm_wide = mode == 1;
    pm_stretch = mode == 2;
    pm_wout = mode != 0;
}

static void init_camera(void) {
    Camera* cam = &gCameras[CAM_DEFAULT];

    gDisplayContext = &dc;
    cam->flags = 1;
    cam->flags &= ~(CAMERA_FLAG_DISABLED | CAMERA_FLAG_ORTHO);
    cam->updateMode = CAM_UPDATE_NO_INTERP;
    cam->nearClip = 16;
    cam->farClip = 4096;
    cam->params.basic.skipRecalc = false;
    cam->params.basic.dist = 600;
    cam->params.basic.fovScale = 100; /* vfov 25, the world camera */
    cam->params.basic.pitch = 15;
    cam->params.basic.yaw = 0;
    cam->params.basic.offsetY = 0;
    cam->lookAt_obj_target.y = 30.0f; /* the followed point is below the centre, like the world cameras */
    set_cam_viewport(CAM_DEFAULT, 12, 20, 296, 200);
}

static void follow_player(void) {
    gCameras[CAM_DEFAULT].targetPos.x = gPlayerStatus.pos.x;
    gCameras[CAM_DEFAULT].targetPos.y = gPlayerStatus.pos.y;
    gCameras[CAM_DEFAULT].targetPos.z = gPlayerStatus.pos.z;
    update_cameras();
}

static void init_player(void) {
    PlayerStatus* ps = &gPlayerStatus;

    ps->walkSpeed = 2.0f;
    ps->runSpeed = 4.0f;
    ps->colliderHeight = 37;
    ps->colliderDiameter = 26;
    ps->curAlpha = ps->prevAlpha = 255;
    ps->actionState = ACTION_STATE_IDLE;
    ps->prevActionState = ACTION_STATE_IDLE;
    ps->flags = PS_FLAG_ACTION_STATE_CHANGED;
}

static void init_enemies(void) {
    s32 i;

    gGameStatusPtr->context = CONTEXT_WORLD;
    clear_npcs();
    aiSettings.moveSpeed = 1.8f;
    aiSettings.moveTime = 40;
    aiSettings.waitTime = 20;
    aiSettings.alertRadius = 80.0f;
    aiSettings.playerSearchInterval = 4;
    aiSettings.chaseSpeed = 3.0f;
    aiSettings.chaseTurnRate = 15.0f;
    aiSettings.chaseUpdateInterval = 10;
    aiSettings.chaseRadius = 120.0f;
    aiSettings.unk_AI_2C = 1;
    gCurrentEncounter.numEncounters = 1;
    gCurrentEncounter.encounterList[0] = &encounter;
    encounter.count = NENEMY;
    for (i = 0; i < NENEMY; i++) {
        Npc* npc = &npcs[i];
        Enemy* enemy = &enemies[i];
        EnemyTerritory* t = &territories[i];
        /* two enemies near the player, four far out where the off screen rule decides */
        static const s16 at[NENEMY][2] = { { 430, 200 }, { -260, 90 }, { 520, 0 }, { -560, 40 }, { 150, -900 }, { 430, 330 } };

        npc->flags = NPC_FLAG_GRAVITY | 1;
        npc->npcID = i;
        npc->pos.x = at[i][0];
        npc->pos.z = at[i][1];
        npc->collisionHeight = 24;
        npc->collisionDiameter = 24;
        npc->yaw = 45 * i;
        gWorldNpcList[i] = npc;
        t->wander.centerPos.x = at[i][0];
        t->wander.centerPos.z = at[i][1];
        t->wander.wanderSize.x = 140;
        t->wander.wanderSize.z = 140;
        t->wander.detectPos.x = at[i][0];
        t->wander.detectPos.z = at[i][1];
        t->wander.detectSize.x = 200;
        t->wander.detectSize.z = 200;
        t->wander.moveSpeedOverride = -1;
        enemy->npcID = i;
        enemy->territory = t;
        enemy->npcSettings = &npcSettings;
        enemy->animList = animList;
        encounter.enemy[i] = enemy;
        aiScripts[i].owner1.enemy = enemy;
        aiArgs[i][0] = (Bytecode)&aiSettings;
        aiScripts[i].ptrReadPos = aiArgs[i];
    }
}

static u32 bits(f32 f) {
    union { f32 f; u32 u; } v;
    v.f = f;
    return v.u;
}

/* The real demo init and the real launch of one demo scene: the demo owns the pad and the seed of the scene from here. */
static void launch_scene(s32 scene) {
    gGameStatusPtr->demoState = DEMO_STATE_NONE;
    state_init_demo();
    gGameStatusPtr->nextDemoScene = scene;
    state_step_demo();
}

/* The user left a game with every cheat on and the title ran into the demo. */
static void cheats_on(void) {
    int k;

    for (k = 0; k < 6; k++) {
        pm_cheat_set(k, 1);
    }
    pm_cheat_moon_set(1);
}

/* gRandSeed after the launch of each demo scene, and after the step that ends the loop (it sets no seed). */
static int seeds(u32 boot) {
    s32 n;

    for (n = 0; n <= LAST_DEMO_SCENE_IDX; n++) {
        gRandSeed = boot;
        launch_scene(n);
        printf("%d %08x\n", n, gRandSeed);
    }
    return 0;
}

static int trace(int mode, u32 seed, int script, int noise, int steps) {
    s32 s, i;
    s32 moved = 0, suspended = 0, states = 0, jumps = 0;
    f32 startX = 0, startZ = 0;

    set_mode(mode);
    gRandSeed = seed; /* the seed of this boot (pm_os.c osGetCount salt) */
    gGameStatusPtr->contBitPattern = 1;
    clear_input();
    if (getenv("MT_CHEATS")) {
        cheats_on();
    }
    launch_scene(demos[script].scene);
    init_camera();
    init_player();
    init_enemies();
    follow_player();
    clear_script_list();
    start_script(demos[script].script, EVT_PRIORITY_1, 0);

    for (s = 0; s < steps; s++) {
        PlayerStatus* ps = &gPlayerStatus;

        if (noise) { /* a hand on the console: stick and d-pad only, no A, B, Z or Start */
            mt_pad.stick_x = (s * 37) % 160 - 80;
            mt_pad.stick_y = (s * 53) % 160 - 80;
            mt_pad.button = (s & 4) ? (BUTTON_D_LEFT | BUTTON_C_UP | BUTTON_L) : 0;
        }
        update_input();
        gGameStatusPtr->frameCounter++;
        update_scripts();
        update_encounters_neutral();
        update_player();
        for (i = 0; i < NENEMY; i++) {
            if (!(enemies[i].flags & ENEMY_FLAG_SUSPENDED)) {
                BasicAI_Main(&aiScripts[i], s == 0);
                if (aiScripts[i].functionTemp[0] > AI_STATE_WANDER) {
                    states |= 1 << (aiScripts[i].functionTemp[0] & 31);
                }
            } else {
                suspended++;
            }
        }
        follow_player();
        rand_int(1); /* the end of step_game_loop */
        pm_cheat_tick(); /* pm_warp_tick, after the game logic of the step */

        if (s == 0) {
            startX = ps->pos.x;
            startZ = ps->pos.z;
        }
        if (ps->actionState == ACTION_STATE_JUMP) {
            jumps++;
        }
        printf("s %d rng %08x enc %d,%d in %04x %d %d ps %d %08x %08x %08x %08x cam %d %d %08x", s, gRandSeed, gEncounterState, gCurrentEncounter.hitType,
            gGameStatusPtr->curButtons[0] & 0xFFFF, gGameStatusPtr->stickX[0], gGameStatusPtr->stickY[0], ps->actionState, bits(ps->pos.x), bits(ps->pos.y), bits(ps->pos.z),
            bits(ps->targetYaw), gCameras[CAM_DEFAULT].targetScreenCoords.x, gCameras[CAM_DEFAULT].targetScreenCoords.y, bits(gCameras[CAM_DEFAULT].yinterpRate));
        for (i = 0; i < NENEMY; i++) {
            printf(" e %08x %08x %08x %d", bits(npcs[i].pos.x), bits(npcs[i].pos.z), bits(npcs[i].yaw), !!(enemies[i].flags & ENEMY_FLAG_SUSPENDED));
        }
        printf("\n");
    }
    /* coverage of the run: a trace with no movement proves nothing */
    fprintf(stderr, "cover player_x %d player_z %d jumps %d suspended %d ai_states %x\n", (int)(gPlayerStatus.pos.x - startX), (int)(gPlayerStatus.pos.z - startZ), jumps, suspended, states);
    return 0;
}

/* The off screen rule of update_encounters_neutral over a grid of enemy positions: one line per point with the freeze result. */
static int freeze(int mode) {
    s32 x, y, z;

    set_mode(mode);
    gGameStatusPtr->demoState = DEMO_STATE_ACTIVE;
    init_camera();
    init_player();
    init_enemies();
    follow_player();
    clear_script_list();
    encounter.count = 1;
    gOverrideFlags = GLOBAL_OVERRIDES_40; /* the freeze rule only, no battle contact */
    for (x = -900; x <= 900; x += 3) {
        for (y = -300; y <= 400; y += 50) {
            for (z = -600; z <= 200; z += 200) {
                npcs[0].pos.x = x;
                npcs[0].pos.y = y;
                npcs[0].pos.z = z;
                update_encounters_neutral();
                printf("%d %d %d %d\n", x, y, z, !!(enemies[0].flags & ENEMY_FLAG_SUSPENDED));
            }
        }
    }
    return 0;
}

/* Demo input playback: update_input takes the pad of the demo, and a press of A, B, Z or Start ends the demo. */
static int input(void) {
    int fail = 0;
#define CHECK(c, name) if (!(c)) { printf("movetest FAIL input %s\n", name); fail = 1; }

    gGameStatusPtr->contBitPattern = 1;
    clear_input();
    gGameStatusPtr->demoState = DEMO_STATE_ACTIVE;
    gGameStatusPtr->demoStickX = 70;
    gGameStatusPtr->demoStickY = -56;
    gGameStatusPtr->demoButtonInput = BUTTON_A;
    mt_pad.stick_x = -80;
    mt_pad.button = BUTTON_D_UP;
    update_input();
    CHECK(gGameStatusPtr->stickX[0] == 66 && gGameStatusPtr->stickY[0] == -52, "stick");
    CHECK((gGameStatusPtr->curButtons[0] & BUTTON_A) && !(gGameStatusPtr->curButtons[0] & BUTTON_D_UP), "buttons");
    CHECK((gGameStatusPtr->curButtons[0] & (BUTTON_STICK_RIGHT | BUTTON_STICK_DOWN)) == (BUTTON_STICK_RIGHT | BUTTON_STICK_DOWN), "stick buttons");
    CHECK(gGameStatusPtr->pressedButtons[0] & BUTTON_A, "press edge");
    update_input();
    CHECK(!(gGameStatusPtr->pressedButtons[0] & BUTTON_A) && (gGameStatusPtr->curButtons[0] & BUTTON_A), "held");
    CHECK(gGameStatusPtr->demoState == DEMO_STATE_ACTIVE, "d-pad keeps the demo");
    mt_pad.button = BUTTON_START;
    update_input();
    CHECK(gGameStatusPtr->demoState == DEMO_STATE_CHANGE_MAP, "start ends the demo");
    cheats_on();
    CHECK(!pm_cheat_action_on(), "perfect action commands in the demo");
    gGameStatusPtr->demoState = DEMO_STATE_NONE;
    CHECK(pm_cheat_action_on(), "perfect action commands outside the demo");
    return fail;
}

int main(int argc, char** argv) {
    if (argc >= 6 && argv[1][0] == 't') {
        return trace(atoi(argv[2]), strtoul(argv[3], NULL, 0), atoi(argv[4]), atoi(argv[5]), argc > 6 ? atoi(argv[6]) : 270);
    }
    if (argc == 3 && argv[1][0] == 's') {
        return seeds(strtoul(argv[2], NULL, 0));
    }
    if (argc == 3 && argv[1][0] == 'f') {
        return freeze(atoi(argv[2]));
    }
    return input();
}
