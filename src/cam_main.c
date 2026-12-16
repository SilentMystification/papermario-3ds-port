#include "common.h"
#include "camera.h"
#include "nu/nusys.h"
#include "hud_element.h"
#include "camera.h"
#include "nd_geo.h"
#include "nd.h"
#include "pm_vpwide.h" /* WIDEVP */

extern int pm_wide; /* F07-2 */
extern int pm_wout, pm_stretch; /* FSUI2: pm_gpu.c */
/* PT53, PT54: with wide the standard game view (12 20 296 200) becomes the whole 320 x 240 picture. The vertical field of view stays the original one, so the 200 rows fill the 240 rows (zoom 6 / 5).
 * The aspect is 320 / 240 * 1.25. The world grows to the sides only. */
s32 pm_wide_cam(Camera* c) {
    return pm_wide && (c == &gCameras[CAM_DEFAULT] || c == &gCameras[CAM_BATTLE]) && c->viewportStartX == 0 && c->viewportStartY == 0 && c->viewportW == 320 && c->viewportH == 240;
}
s32 pm_wout_cam(Camera* c) { /* FSUI2: the 3D draw is at 1.25 x and a 2D draw at 40 + x: the wide full view, or the main and battle views in Fullscreen */
    return pm_wide_cam(c) || (pm_stretch && (c == &gCameras[CAM_DEFAULT] || c == &gCameras[CAM_BATTLE]));
}
/* MOVETEST: game logic reads screen coordinates of the original N64 view in every display mode (pm_get_logic_screen_coords).
 * pm_logic_on[id]: pm_logic_mtx[id] holds the projection of the original view (update_cameras). */
static u8 pm_logic_on[CAM_BATTLE + 1];
static Matrix4f pm_logic_mtx[CAM_BATTLE + 1];
/* The view of this camera is the whole picture. No game code sets 0 0 320 240: set_cam_viewport made it from 12 20 296 200 (PT53). */
static s32 pm_vp_grown(Camera* c) {
    return c->viewportStartX == 0 && c->viewportStartY == 0 && c->viewportW == 320 && c->viewportH == 240;
}

f32 pm_wide_lead_ratio(Camera* c) { /* the camera lead keeps the ratio of the original view */
    return (c == &gCameras[CAM_DEFAULT] || c == &gCameras[CAM_BATTLE]) && pm_vp_grown(c) ? 296.0f / 200.0f : (f32)c->viewportW / (f32)c->viewportH;
}
extern void pm_interp_open(unsigned a, unsigned b); /* F06-2 */
extern void pm_interp_close(void);
extern void pm_interp_dont_camera(void); /* F06-4 */
#define FI_OPEN(n, t) pm_interp_open((unsigned)(n), (t))
#define FI_CLOSE() pm_interp_close()
void render_models(void);
void execute_render_tasks(void);
void render_item_entities(void);

f32 CamLengthScale;
s16 gCurrentCamID;
u16* nuGfxCfb_ptr;
DisplayContext* gDisplayContext;
Camera gCameras[4];

void update_cameras(void) {
    s32 i;

    for (i = 0; i < ARRAY_COUNT(gCameras); i++) {
        Camera* cam = &gCameras[i];
        s32 sx;
        s32 sy;
        s32 sz;

        if (cam->flags == 0 || cam->flags & CAMERA_FLAG_DISABLED) {
            continue;
        }

        gCurrentCamID = i;

        switch (cam->updateMode) {
            case CAM_UPDATE_FROM_ZONE:
                update_camera_zone_interp(cam);
                break;
            case CAM_UPDATE_MINIMAL:
                update_camera_minimal(cam);
                break;
            case CAM_UPDATE_UNUSED_RADIAL:
                update_camera_unused_radial(cam);
                break;
            case CAM_UPDATE_INTERP_POS:
                update_camera_interp_pos(cam);
                break;
            case CAM_UPDATE_UNUSED_CONFINED:
                update_camera_unused_confined(cam);
                break;
            case CAM_UPDATE_UNUSED_LEADING:
                update_camera_unused_leading(cam);
                break;
            case CAM_UPDATE_NO_INTERP:
            default:
                update_camera_no_interp(cam);
                break;
        }

        guLookAtReflectF(cam->mtxViewPlayer, &gDisplayContext->lookAt, cam->lookAt_eye.x, cam->lookAt_eye.y, cam->lookAt_eye.z, cam->lookAt_obj.x, cam->lookAt_obj.y, cam->lookAt_obj.z, 0, 1.0f, 0);

        if (!(cam->flags & CAMERA_FLAG_ORTHO)) {
            if (i <= CAM_BATTLE) { /* STEREO: zero parallax at the camera target */
                extern float pm_eye_conv;
                f32 ex = cam->lookAt_eye.x - cam->lookAt_obj.x, ey = cam->lookAt_eye.y - cam->lookAt_obj.y, ez = cam->lookAt_eye.z - cam->lookAt_obj.z;
                pm_eye_conv = sqrtf(ex * ex + ey * ey + ez * ez);
            }
            if (cam->flags & CAMERA_FLAG_LEAD_PLAYER) {
                create_camera_leadplayer_matrix(cam);
            }

            guPerspectiveF(cam->mtxPerspective, &cam->perspNorm, cam->vfov, (f32) cam->viewportW / (f32) cam->viewportH * (pm_wide && i <= CAM_BATTLE ? 1.25f : 1.0f), (f32) cam->nearClip, (f32) cam->farClip, 1.0f);

            if (cam->flags & CAMERA_FLAG_SHAKING) {
                guMtxCatF(cam->mtxViewShaking, cam->mtxPerspective, cam->mtxPerspective);
            }

            if (cam->flags & CAMERA_FLAG_LEAD_PLAYER) {
                guMtxCatF(cam->mtxViewLeading, cam->mtxPerspective, cam->mtxPerspective);
            }

            guMtxCatF(cam->mtxViewPlayer, cam->mtxPerspective, cam->mtxPerspective);

            if (i <= CAM_BATTLE) { /* MOVETEST: the same projection with the aspect of the original view */
                pm_logic_on[i] = pm_wide || pm_vp_grown(cam);
                if (pm_logic_on[i]) {
                    u16 persp;

                    guPerspectiveF(pm_logic_mtx[i], &persp, cam->vfov, pm_vp_grown(cam) ? 296.0f / 200.0f : (f32) cam->viewportW / (f32) cam->viewportH, (f32) cam->nearClip, (f32) cam->farClip, 1.0f);
                    if (cam->flags & CAMERA_FLAG_SHAKING) {
                        guMtxCatF(cam->mtxViewShaking, pm_logic_mtx[i], pm_logic_mtx[i]);
                    }
                    if (cam->flags & CAMERA_FLAG_LEAD_PLAYER) {
                        guMtxCatF(cam->mtxViewLeading, pm_logic_mtx[i], pm_logic_mtx[i]);
                    }
                    guMtxCatF(cam->mtxViewPlayer, pm_logic_mtx[i], pm_logic_mtx[i]);
                }
            }
        } else {
            if (i <= CAM_BATTLE) {
                pm_logic_on[i] = false;
            }
            f32 w = cam->viewportW;
            f32 h = cam->viewportH;

            guOrthoF(cam->mtxPerspective, -w * 0.5, w * 0.5, -h * 0.5, h * 0.5, -1000.0f, 1000.0f, 1.0f);
        }

        /* MOVETEST: update_player_input and calculate_camera_yinterp_rate (7B440.c) read targetScreenCoords: original view */
        pm_get_logic_screen_coords(CAM_DEFAULT, cam->targetPos.x, cam->targetPos.y, cam->targetPos.z, &sx, &sy, &sz);
        cam->targetScreenCoords.x = sx;
        cam->targetScreenCoords.y = sy;
        cam->targetScreenCoords.z = sz;
    }

    gCurrentCamID = CAM_DEFAULT;
}

extern int pm_ph_on;
#include "nd_tx.h"
#include "nd_st.h"
#include "nd_val.h"
#include "nd_xf.h"
void render_frame(s32 isSecondPass) {
    s32 camID;

    if (!isSecondPass) {
        gCurrentCamID = CAM_DEFAULT;
        mdl_update_transform_matrices();
    }

    if (isSecondPass) {
        camID = CAM_HUD;
    } else {
        camID = CAM_DEFAULT;
    }

    // first pass:  loop uses camIDs from CAM_DEFAULT to CAM_HUD - 1
    // second pass: loop only uses CAM_HUD
    isSecondPass = 1 - isSecondPass;

    for (; camID < ARRAY_COUNT(gCameras) - isSecondPass; camID++) {
        Camera* camera = &gCameras[camID];
        u16 matrixListPos;

        if (camera->flags == 0 || (camera->flags & (CAMERA_FLAG_NO_DRAW | CAMERA_FLAG_DISABLED))) {
            continue;
        }

        gCurrentCamID = camID;
        FI_OPEN("camera_render", 0xC0000000u | (((u32)camID << 8) & 0xFF00) | (((u32)camera << 16) & 0x0FFF0000));

        if (camera->fpDoPreRender != nullptr) {
            camera->fpDoPreRender(camera);
        } else {
            s32 ulx;
            s32 uly;
            s32 lrx;
            s32 lry;


            ulx = camera->viewportStartX;
            uly = camera->viewportStartY;
            lrx = ulx + camera->viewportW;
            lry = uly + camera->viewportH;

            if (ulx < 0) {
                ulx = 0;
            }
            if (uly < 0) {
                uly = 0;
            }
            if (lrx < 1) {
                lrx = 1;
            }
            if (lry < 1) {
                lry = 1;
            }

            if (ulx > SCREEN_WIDTH - 1) {
                ulx = SCREEN_WIDTH - 1;
            }
            if (uly > SCREEN_HEIGHT - 1) {
                uly = SCREEN_HEIGHT - 1;
            }
            if (lrx > SCREEN_WIDTH) {
                lrx = SCREEN_WIDTH;
            }
            if (lry > SCREEN_HEIGHT) {
                lry = SCREEN_HEIGHT;
            }

            FI_OPEN("camera_persp", 0);
            guMtxF2L(camera->mtxPerspective, &gDisplayContext->camPerspMatrix[gCurrentCamID]);
            FI_CLOSE();
            /* RECROOT: the camera setup range (was cam_a and cam_b, nd_scomp_rec), one setter per unit in the N64 order. */
            nd_xf_viewport(PM_VP(&camera->vp));
            nd_pso_geom_clr(G_SHADE | G_CULL_BOTH | G_FOG | G_LIGHTING | G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_LOD | G_SHADING_SMOOTH);
            nd_tex_on(0, 0, 0, G_TX_RENDERTILE, G_OFF);
            nd_pso_cyc(G_CYC_1CYCLE);
            nd_pso_pipe(G_PM_NPRIMITIVE);
            nd_pso_scis(G_SC_NON_INTERLACE, ulx, uly, lrx, lry);
            nd_pso_lod(G_TL_TILE);
            nd_pso_lut(G_TT_NONE);
            nd_pso_detail(G_TD_CLAMP);
            nd_pso_persp(G_TP_PERSP);
            nd_pso_filt(G_TF_BILERP);
            nd_pso_conv(G_TC_FILT);
            nd_pso_cc(G_CC_SHADE, G_CC_SHADE);
            nd_pso_combkey(G_CK_NONE);
            nd_pso_alcmp(G_AC_NONE);
            nd_pso_rm(G_RM_OPA_SURF, G_RM_OPA_SURF2);
            nd_pso_dither(G_CD_DISABLE);
            nd_xf_clip(FRUSTRATIO_2);
            nd_target_end();
            nd_xf_pnorm(0);
            nd_xf_push(&gDisplayContext->camPerspMatrix[gCurrentCamID], G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_PROJECTION);
        }

        camera->mtxBillboard = &gDisplayContext->matrixStack[gMatrixListPos];
        matrixListPos = gMatrixListPos++;
        FI_OPEN("camera_billboard", 0);
        guRotate(&gDisplayContext->matrixStack[matrixListPos], -camera->curBoomYaw, 0.0f, 1.0f, 0.0f);
        FI_CLOSE();
        camera->vpAlt.vp.vtrans[0] = camera->vp.vp.vtrans[0] + gGameStatusPtr->altViewportOffset.x;
        camera->vpAlt.vp.vtrans[1] = camera->vp.vp.vtrans[1] + gGameStatusPtr->altViewportOffset.y;

        if (!(camera->flags & CAMERA_FLAG_ORTHO)) {
            if (gCurrentCamID != CAM_HUD) {
                if (!(camera->flags & CAMERA_FLAG_RENDER_ENTITIES)) {
                    { NDT_B(tg_e); render_entities(); NDT_E(tg_e, NDT_GENT); }
                }
                if (!(camera->flags & CAMERA_FLAG_RENDER_MODELS)) {
                    { NDT_B(tg_m); render_models(); NDT_E(tg_m, NDT_GMDL); }
                }
                { NDT_B(tg_p); render_player(); NDT_E(tg_p, NDT_GPLY); }
                { NDT_B(tg_n); render_npcs(); NDT_E(tg_n, NDT_GNPC); }
                { NDT_B(tg_w); render_workers_scene(); NDT_E(tg_w, NDT_GWRK); }
                { NDT_B(tg_f); render_effects_scene(); NDT_E(tg_f, NDT_GFX); }
                { NDT_B(tg_t); execute_render_tasks(); NDT_E(tg_t, NDT_GTASK); }
                FI_OPEN("cam_hud_elements", 0);
                { NDT_B(tg_h); render_transformed_hud_elements(); NDT_E(tg_h, NDT_GTHUD); }
                FI_CLOSE();
            } else {
                guOrthoF(camera->mtxPerspective, 0.0f, SCREEN_WIDTH, -SCREEN_HEIGHT, 0.0f, -1000.0f, 1000.0f,
                            1.0f);
                FI_OPEN("camera_persp_hud", 0);
                guMtxF2L(camera->mtxPerspective, &gDisplayContext->camPerspMatrix[gCurrentCamID]);
                FI_CLOSE();
                nd_xf_push(&gDisplayContext->camPerspMatrix[gCurrentCamID], G_MTX_NOPUSH |
                            G_MTX_LOAD | G_MTX_PROJECTION);
                FI_OPEN("cam_hud_elements", 0);
                { NDT_B(tg_k); render_transformed_hud_elements(); NDT_E(tg_k, NDT_GTHUD); }
                FI_CLOSE();
                FI_OPEN("cam_item_entities", 0);
                render_item_entities();
                FI_CLOSE();
            }
        } else {
            render_workers_scene();
            execute_render_tasks();
        }

        if (camera->fpDoPostRender != nullptr) {
            camera->fpDoPostRender(camera);
        }

        nd_target_end();
        FI_CLOSE();
    }
}

void create_cameras(void) {
    CameraInitData camData;
    CameraInitData* camDataPtr = &camData;
    s32 i;

    CamLengthScale = 1.0f;

    for (i = 0; i < ARRAY_COUNT(gCameras); i++) {
        gCameras[i].flags = 0;
    }

    camDataPtr->flags = CAMERA_FLAG_DISABLED;
    camDataPtr->updateMode = CAM_UPDATE_MINIMAL;
    camDataPtr->viewWidth = 160;
    camDataPtr->viewHeight = 120;
    camDataPtr->viewStartX = 0;
    camDataPtr->viewStartY = 0;
    camDataPtr->nearClip = 8;
    camDataPtr->farClip = 16384;
    camDataPtr->vfov = 50;
    initialize_next_camera(camDataPtr);

    camDataPtr->flags = CAMERA_FLAG_DISABLED;
    camDataPtr->updateMode = CAM_UPDATE_MINIMAL;
    camDataPtr->viewWidth = 160;
    camDataPtr->viewHeight = 120;
    camDataPtr->viewStartX = 160;
    camDataPtr->viewStartY = 0;
    camDataPtr->nearClip = 8;
    camDataPtr->farClip = 16384;
    camDataPtr->vfov = 50;
    initialize_next_camera(camDataPtr);

    camDataPtr->flags = CAMERA_FLAG_DISABLED;
    camDataPtr->updateMode = CAM_UPDATE_MINIMAL;
    camDataPtr->viewWidth = 160;
    camDataPtr->viewHeight = 120;
    camDataPtr->viewStartX = 0;
    camDataPtr->viewStartY = 120;
    camDataPtr->nearClip = 8;
    camDataPtr->farClip = 16384;
    camDataPtr->vfov = 50;
    initialize_next_camera(camDataPtr);

    camDataPtr->flags = CAMERA_FLAG_DISABLED;
    camDataPtr->updateMode = CAM_UPDATE_MINIMAL;
    camDataPtr->viewWidth = 160;
    camDataPtr->viewHeight = 120;
    camDataPtr->viewStartX = 160;
    camDataPtr->viewStartY = 120;
    camDataPtr->nearClip = 8;
    camDataPtr->farClip = 16384;
    camDataPtr->vfov = 50;
    initialize_next_camera(camDataPtr);
}

void create_cameras_unused(void) {
    CameraInitData camData;
    CameraInitData* camDataPtr = &camData;
    s32 i;

    for (i = 0; i < ARRAY_COUNT(gCameras); i++) {
        gCameras[i].flags = 0;
    }

    camDataPtr->flags = CAMERA_FLAG_DISABLED;
    camDataPtr->updateMode = CAM_UPDATE_MINIMAL;
    camDataPtr->viewWidth = 160;
    camDataPtr->viewHeight = 120;
    camDataPtr->viewStartX = 0;
    camDataPtr->viewStartY = 0;
    camDataPtr->nearClip = 8;
    camDataPtr->farClip = 16384;
    camDataPtr->vfov = 50;
    initialize_next_camera(camDataPtr);

    camDataPtr->flags = CAMERA_FLAG_DISABLED;
    camDataPtr->updateMode = CAM_UPDATE_MINIMAL;
    camDataPtr->viewWidth = 160;
    camDataPtr->viewHeight = 120;
    camDataPtr->viewStartX = 160;
    camDataPtr->viewStartY = 0;
    camDataPtr->nearClip = 8;
    camDataPtr->farClip = 16384;
    camDataPtr->vfov = 50;
    initialize_next_camera(camDataPtr);

    camDataPtr->flags = CAMERA_FLAG_DISABLED;
    camDataPtr->updateMode = CAM_UPDATE_MINIMAL;
    camDataPtr->viewWidth = 160;
    camDataPtr->viewHeight = 120;
    camDataPtr->viewStartX = 0;
    camDataPtr->viewStartY = 120;
    camDataPtr->nearClip = 8;
    camDataPtr->farClip = 16384;
    camDataPtr->vfov = 50;
    initialize_next_camera(camDataPtr);

    camDataPtr->flags = CAMERA_FLAG_DISABLED;
    camDataPtr->updateMode = CAM_UPDATE_MINIMAL;
    camDataPtr->viewWidth = 160;
    camDataPtr->viewHeight = 120;
    camDataPtr->viewStartX = 160;
    camDataPtr->viewStartY = 120;
    camDataPtr->nearClip = 8;
    camDataPtr->farClip = 16384;
    camDataPtr->vfov = 50;
    initialize_next_camera(camDataPtr);
}

Camera* initialize_next_camera(CameraInitData* initData) {
    Camera* camera;
    s32 camID;

    for (camID = 0; camID < ARRAY_COUNT(gCameras); camID++) {
        camera = &gCameras[camID];

        if (camera->flags == 0) {
            break;
        }
    }

    ASSERT(camID < ARRAY_COUNT(gCameras));

    camera->flags = initData->flags | CAMERA_FLAG_INITIALIZED | CAMERA_FLAG_LEAD_PLAYER;
    camera->moveFlags = 0;
    camera->lookAt_eye.x = 0;
    camera->lookAt_eye.y = 0;
    camera->lookAt_eye.z = 0;
    camera->lookAt_obj.x = 0;
    camera->lookAt_obj.y = 0;
    camera->lookAt_obj.z = -100.0f;
    camera->curYaw = 0.0f;
    camera->curBoomLength = 0;
    camera->targetOffsetY = 0;
    camera->curBoomYaw = 0.0f;
    camera->targetBoomYaw = 0.0f;
    camera->unk_8C = 0.0f;
    camera->updateMode = initData->updateMode;
    camera->needsInit = true;
    pm_interp_dont_camera();
    camera->nearClip = initData->nearClip;
    camera->farClip = initData->farClip;
    camera->vfov = initData->vfov;
    camera->params.world.zoomPercent = 100;
    set_cam_viewport(camID, initData->viewStartX, initData->viewStartY, initData->viewWidth, initData->viewHeight);
    camera->unk_212 = -1;
    camera->needsInitialConstrainDir = true;
    camera->bgColor[0] = 0;
    camera->bgColor[1] = 0;
    camera->bgColor[2] = 0;
    camera->unk_C0 = 0;
    camera->lookAt_obj_target.x = 0;
    camera->lookAt_obj_target.y = 0;
    camera->lookAt_obj_target.z = 0;
    camera->targetPos.x = 0;
    camera->targetPos.y = 0;
    camera->targetPos.z = 0;
    camera->unk_98 = 0;
    camera->unk_9C = 0;
    camera->fpDoPreRender = nullptr;
    camera->fpDoPostRender = nullptr;
    camera->leadAmount = 0.0f;
    camera->targetLeadAmount = 0.0f;
    camera->leadInterpAlpha = 0.0f;
    camera->accumulatedStickLead = 0.0f;
    camera->increasingLeadInterp = false;
    camera->prevLeadPosX = 0.0f;
    camera->prevLeadPosZ = 0.0f;
    camera->leadConstrainDir = 0;
    camera->prevLeadSettings = nullptr;
    camera->panActive = false;
    camera->followPlayer = false;
    camera->unk_C4 = 1000.0f;
    camera->leadAmtScale = 0.2f;
    camera->moveSpeed = 1.0f;
    return camera;
}

void set_cam_viewport(s16 id, s16 x, s16 y, s16 width, s16 height) {
    Camera* camera = &gCameras[id];

    if (pm_vp_wide_full(pm_wide, id == CAM_DEFAULT || id == CAM_BATTLE, x, y, width, height)) {
        x = 0; y = 0; width = 320; height = 240; /* PT53, PT54; WIDEVP: title and logos (12 28 296 184) too */
    }

    camera->viewportW = width;
    camera->viewportH = height;
    camera->viewportStartX = x;
    camera->viewportStartY = y;

    camera->vp.vp.vscale[0] = 2.0f * camera->viewportW;
    camera->vp.vp.vscale[1] = 2.0f * camera->viewportH;
    camera->vp.vp.vscale[2] = 0x1FF;
    camera->vp.vp.vscale[3] = 0;

    camera->vp.vp.vtrans[0] = 4 * (s16) ((u16) camera->viewportStartX + (camera->viewportW / 2));
    camera->vp.vp.vtrans[1] = (s16) ((u16) camera->viewportStartY + (camera->viewportH / 2));
    camera->vp.vp.vtrans[1] = 4 * camera->vp.vp.vtrans[1];
    camera->vp.vp.vtrans[2] = 0x1FF;
    camera->vp.vp.vtrans[3] = 0;

    camera->vpAlt.vp.vscale[0] = 2.0f * camera->viewportW;
    camera->vpAlt.vp.vscale[1] = 2.0f * camera->viewportH;
    camera->vpAlt.vp.vscale[2] = 0x1FF;
    camera->vpAlt.vp.vscale[3] = 0;

    camera->vpAlt.vp.vtrans[0] = gGameStatusPtr->altViewportOffset.x + 4 * (s16) ((u16) camera->viewportStartX + (camera->viewportW / 2));
    camera->vpAlt.vp.vtrans[1] = gGameStatusPtr->altViewportOffset.y + 4 * (s16) ((u16) camera->viewportStartY + (camera->viewportH / 2));
    camera->vpAlt.vp.vtrans[2] = 0x200;
    camera->vpAlt.vp.vtrans[3] = 0;

    if (pm_wout && id == CAM_TATTLE) { /* TATTLEAR: the 3D view fills the 2D tattle window (40 + x, 1:1): 3D x = (x + 40) * 4 / 5 */
        camera->vp.vp.vscale[0] = (s16) (camera->viewportW * 8 / 5);
        camera->vp.vp.vtrans[0] = (s16) ((camera->viewportStartX * 2 + camera->viewportW + 80) * 8 / 5);
        camera->vpAlt.vp.vscale[0] = camera->vp.vp.vscale[0];
        camera->vpAlt.vp.vtrans[0] = gGameStatusPtr->altViewportOffset.x + camera->vp.vp.vtrans[0];
    }
}

void get_cam_viewport(s32 camID, u16* x, u16* y, u16* width, u16* height) {
    *width = gCameras[camID].viewportW;
    *height = gCameras[camID].viewportH;
    *x = gCameras[camID].viewportStartX;
    *y = gCameras[camID].viewportStartY;
}

/* UA1 numeric check (debug only): 2D px of a world point as the 3D draw puts it on the 400 px screen. The draw maps NDC x to
 * 200 + 200 ndc with wide (1.25 x 160 viewport, 200 centre) and to 200 + 160 ndc without (rebuild_3d, pm_gpu.c:196-197). */
f32 pm_debug_draw_px(s32 camID, f32 x, f32 y, f32 z) {
    Camera* camera = &gCameras[camID];
    f32 tW, tZ, tY, tX;

    transform_point(camera->mtxPerspective, x, y, z, 1.0f, &tX, &tY, &tZ, &tW);
    if (tW < 0.01f && tW > -0.01f) {
        return -9999.0f;
    }
    /* the draw centre and half size come from the camera viewport (rebuild_3d: vp_tx, vp_sx), +40 px without wide */
    if (pm_wout_cam(camera)) {
        return 1.25f * ((f32) camera->viewportStartX + (f32) camera->viewportW * 0.5f + (f32) camera->viewportW * 0.5f * (tX / tW));
    }
    return 40.0f + (f32) camera->viewportStartX + (f32) camera->viewportW * 0.5f + (f32) camera->viewportW * 0.5f * (tX / tW);
}

/* WIDE3: the 2D x of a 3D screen x of a camera's full view (pm_wide_cam): the 3D draw scales x by 1.25 with wide and the 2D draw adds the
 * 40 px gutter, so game x = 1.25 x - 40 (UA1). Shared by get_screen_coords and the shop prices (shops.c). 4:3 and other views: x unchanged. */
s32 pm_wide_draw_x(Camera* camera, s32 x) {
    return pm_wout_cam(camera) ? (s32) (x * 1.25f) - 40 : x;
}

/* QUIZMO2: a fixed N64 screen place of the 3D view (10.2 or pixel units, centre c = 160 or 120 in the same units) in the grown wide
 * view (pm_wide_cam): the 3D content is 240 / 200 = 6 / 5 of its N64 size about the centre. Other views: v unchanged. */
s32 pm_wide_n64_pt(Camera* camera, s32 v, s32 c) {
    return pm_wide_cam(camera) ? c + (v - c) * 6 / 5 : v;
}

/* TATTLEAR: the 3D game x that lands on the 2D game x with wide (3D 1.25 x, pm_gpu.c:230; 2D 40 + x, pm_gpu_rect.c:161). up 1 rounds up. */
s32 pm_wide_x3d(s32 x, s32 up) {
    return ((x + 40) * 4 + (up ? 4 : 0)) / 5;
}

static s32 pm_project(Matrix4f mtx, s32 vpX, s32 vpY, s32 vpW, s32 vpH, f32 x, f32 y, f32 z, s32* screenX, s32* screenY, s32* screenZ) {
    f32 tW;
    f32 tZ;
    f32 tY;
    f32 tX;

    transform_point(mtx, x, y, z, 1.0f, &tX, &tY, &tZ, &tW);

    *screenZ = tZ + 5000.0f;
    if (*screenZ < 0) {
        *screenZ = 0;
    } else if (*screenZ > 10000) {
        *screenZ = 10000;
    }

    if (tW < 0.01 && tW > -0.01) {
        *screenX = 0;
        *screenY = 0;
        *screenZ = 0;
        return false;
    } else {
        tW = 1.0f / tW;
        *screenX = (s32) ((vpW / 2) + (tX * tW * vpW * 0.5f)) + vpX;
        *screenY = (s32) ((vpH / 2) - (tY * tW * vpH * 0.5f)) + vpY;
    }
    return true;
}

/* The screen position of a world point on the picture the user sees. For 2D draws only. */
void get_screen_coords(s32 camID, f32 x, f32 y, f32 z, s32* screenX, s32* screenY, s32* screenZ) {
    Camera* camera = &gCameras[camID];

    if (pm_project(camera->mtxPerspective, camera->viewportStartX, camera->viewportStartY, camera->viewportW, camera->viewportH, x, y, z, screenX, screenY, screenZ)) {
        *screenX = pm_wide_draw_x(camera, *screenX);
    }
}

/* MOVETEST: the N64 screen position in every display mode. Game logic that tests a screen position uses this one. */
void pm_get_logic_screen_coords(s32 camID, f32 x, f32 y, f32 z, s32* screenX, s32* screenY, s32* screenZ) {
    Camera* camera = &gCameras[camID];

    if (camID <= CAM_BATTLE && pm_logic_on[camID]) {
        if (pm_vp_grown(camera)) {
            pm_project(pm_logic_mtx[camID], 12, 20, 296, 200, x, y, z, screenX, screenY, screenZ);
        } else {
            pm_project(pm_logic_mtx[camID], camera->viewportStartX, camera->viewportStartY, camera->viewportW, camera->viewportH, x, y, z, screenX, screenY, screenZ);
        }
    } else {
        pm_project(camera->mtxPerspective, camera->viewportStartX, camera->viewportStartY, camera->viewportW, camera->viewportH, x, y, z, screenX, screenY, screenZ);
    }
}

s32 is_outside_cam_viewport_bounds(s32 camID, s32 x, s32 y) {
    s32 startX = gCameras[camID].viewportStartX;
    s32 startY = gCameras[camID].viewportStartY;
    s32 endX = startX + gCameras[camID].viewportW;
    s32 endY = startY + gCameras[camID].viewportH;

    if (x < startX) {
        return true;
    } else if (x > endX) {
        return true;
    } else if (y < startY) {
        return true;
    } else if (y > endY) {
        return true;
    } else {
        return false;
    }
}

void get_cam_viewport_bounds(s32 camID, s32* x, s32* y, s32* width, s32* height) {
    *x = gCameras[camID].viewportStartX;
    *y = gCameras[camID].viewportStartY;
    *width = gCameras[camID].viewportStartX + gCameras[camID].viewportW;
    *height = gCameras[camID].viewportStartY + gCameras[camID].viewportH;
}

void func_8002E82C(s32 camID, s32 arg1) {
    Camera* camera = &gCameras[camID];

    camera->unk_212++;
    ASSERT(camera->unk_212 < 4);

    camera->unk_214[camera->unk_212].unk_0C = arg1;
    camera->unk_214[camera->unk_212].unk_02 = 1;
    camera->unk_214[camera->unk_212].unk_64 = arg1;
    camera->unk_214[camera->unk_212].unk_00 = 0;
}
