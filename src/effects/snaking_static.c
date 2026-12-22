#include "common.h"
#include "pm_interp_fi.h" /* FLKRX8b */
#include "effects_internal.h"
#include "nd_gtab.h"
#include "nd_api.h"
#include "nd_at.h"
#include "nd_tx.h"
#include "nd_val.h"
#include "nd_xf.h"
unsigned pm_frame_count(void);
#include "nd_st.h"

void snaking_static_update(EffectInstance*);
void snaking_static_init(EffectInstance* effect);
void snaking_static_render(EffectInstance* effect);
void snaking_static_appendGfx(void* effect);

NDN_DECL(D_09001000_3B3D90);
NDN_DECL(D_090010F8_3B3E88);

EffectInstance* snaking_static_main(s32 type, f32 posX, f32 posY, f32 posZ, f32 scale, s32 timeLeft) {
    EffectBlueprint effectBp;
    EffectInstance* effect;
    SnakingStaticFXData* data;
    s32 numParts = 22;
    s32 i;

    effectBp.init = snaking_static_init;
    effectBp.update = snaking_static_update;
    effectBp.renderScene = snaking_static_render;
    effectBp.unk_00 = 0;
    effectBp.renderUI = nullptr;
    effectBp.effectID = EFFECT_SNAKING_STATIC;

    effect = create_effect_instance(&effectBp);
    effect->numParts = numParts;

    data = effect->data.snakingStatic = general_heap_malloc(numParts * sizeof(*data));
    ASSERT(data != nullptr);

    data->type = type;
    data->lifeTime = 0;

    if (timeLeft <= 0) {
        data->timeLeft = 1000;
    } else {
        data->timeLeft = timeLeft;
    }

    data->unk_24 = 0;
    data->pos.x = posX;
    data->pos.y = posY;
    data->pos.z = posZ;
    data->scale = scale;

    data->unk_18 = 255;
    data->unk_1C = 230;
    data->unk_20 = 0;

    data->envCol.r = 255;
    data->envCol.g = 255;
    data->envCol.b = 255;

    data++;
    for(i = 1; i < numParts; i++, data++) {
        data->timeLeft = 20;
        data->unk_3C = (i - 1) * 360 / (numParts - 1);
        data->lifeTime = 0;
        data->pos.x = 0;
        data->pos.y = 0;
        data->unk_34 = 1.0f;
        data->unk_40 = i & 15;
    }

    return effect;

}

void snaking_static_init(EffectInstance* effect) {
}

void snaking_static_update(EffectInstance* effect) {
    SnakingStaticFXData* data = effect->data.snakingStatic;
    f32 tempOffsetY;
    f32 tempOffsetX;
    f32 tempPosX;
    f32 tempPosY;
    s32 lifeTime;
    s32 timeLeft;
    s32 i;

    if (effect->flags & FX_INSTANCE_FLAG_DISMISS) {
        effect->flags &= ~FX_INSTANCE_FLAG_DISMISS;
        data->timeLeft = 16;
    }

    if (data->timeLeft < 1000) {
        data->timeLeft--;
    }

    timeLeft = data->timeLeft;
    data->lifeTime++;
    lifeTime = data->lifeTime;

    if (timeLeft < 0) {
        remove_effect(effect);
        return;
    }
    if (timeLeft < 16) {
        data->unk_24 = timeLeft * 16;
    }
    if (lifeTime < 16) {
        data->unk_24 = (lifeTime * 16) + 15;
    }

    data++;
    for (i = 1; i < effect->numParts; i += 3, data += 3) {
        if (data->lifeTime >= data->timeLeft) {
            data->timeLeft = rand_int(50) + 20;
            data->lifeTime = 0;
            data->unk_3C = rand_int(360);
            data->pos.x = 0.0f;
            data->pos.y = 0.0f;
        }
        if (rand_int(100) < 51) {
            tempPosX = data->pos.x;
            tempPosY = data->pos.y;
            tempOffsetX = rand_int(16) - 8;
            tempOffsetY = rand_int(16) - 8;
            data[2] = data[1];
            data[1] = data[0];
            data->pos.x = tempPosX + tempOffsetX;
            data->pos.y = tempPosY + tempOffsetY;
            data->unk_3C = atan2(0.0f, 0.0f, tempOffsetX, tempOffsetY);
            if (tempOffsetX != 0.0f || tempOffsetY != 0.0f) {
                data->unk_34 = sqrtf((tempOffsetX * tempOffsetX) + (tempOffsetY * tempOffsetY));
            } else {
                data->unk_34 = 0.0f;
            }
        }
        data->unk_24 = (sin_deg(((data->lifeTime * 180) / data->timeLeft)) * 1024.0f);
        if (data->unk_24 >= 256) {
            data->unk_24 = 255;
        }
        data->lifeTime++;
    }
    data = effect->data.snakingStatic;
    data++;
    for (i = 1; i < effect->numParts; i++, data++) {
        data->unk_40 = rand_int(15);
    }
}

void snaking_static_render(EffectInstance* effect) {
    RenderTask renderTask;
    RenderTask* retTask;

    renderTask.appendGfx = snaking_static_appendGfx;
    renderTask.appendGfxArg = effect;
    renderTask.dist = 10;
    renderTask.renderMode = RENDER_MODE_CLOUD_NO_ZCMP;

    retTask = queue_render_task(&renderTask);
    retTask->renderMode |= RENDER_TASK_FLAG_REFLECT_FLOOR;
}

void func_E00AE544(void) {
}

void snaking_static_appendGfx(void* effect) {
    EffectInstance* effectTemp = effect;
    SnakingStaticFXData* data = effectTemp->data.snakingStatic;
    Camera* camera = &gCameras[gCurrentCameraID];
    Matrix4f sp18, sp58;
    s32 lifeTime = data->lifeTime;
    s32 unk_24 = data->unk_24;
    s32 primR = data->unk_18;
    s32 primG = data->unk_1C;
    s32 primB = data->unk_20;
    s32 i;

    nd_val_seg(0x09, VIRTUAL_TO_PHYSICAL(((EffectInstance*)effect)->shared->graphics));

    guTranslateF(sp18, data->pos.x, data->pos.y, data->pos.z);
    guScaleF(sp58, data->scale, data->scale, data->scale);
    guMtxCatF(sp58, sp18, sp18);
    guMtxF2L(sp18, &gDisplayContext->matrixStack[gMatrixListPos]);

    nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    nd_xf_push(camera->mtxBillboard, G_MTX_NOPUSH | G_MTX_MUL | G_MTX_MODELVIEW);
    nd_val_env(data->envCol.r, data->envCol.g, data->envCol.b, 0);
    nd_draw_list(NDN(D_09001000_3B3D90), ND_SELF);

    NdParts pb;
    { static unsigned kl_frame = ~0u; if (pm_frame_count() != kl_frame) { kl_frame = pm_frame_count(); pm_log_d("kamek_lightning part draw f%u", kl_frame); } } /* KAMEK2: the until-line of the drec run (one line per frame) */
    { static int kl_armed; if (!kl_armed) { kl_armed = 1; extern void pm_drec_arm(unsigned first, unsigned count); pm_drec_arm(pm_frame_count() + 1u, 20u); } } /* KAMEK3: the drec window of 20 frames from the next frame */
    nd_parts_begin(&pb, 4, 1);
    data++;
    for (i = 1; i < ((EffectInstance*)effect)->numParts; i++, data++) {
        FI_OPEN("snaking_static_loop_198", i); /* FLKRX8b: the loop index is the sub-object key of the draws */
        guTranslateF(sp18, data->pos.x, data->pos.y, 0.0f);
        guRotateF(sp58, data->unk_3C, 0.0f, 0.0f, 1.0f);
        guMtxCatF(sp58, sp18, sp18);
        guScaleF(sp58, data->unk_34 * 0.0625f, data->unk_34 * 0.0625f, 1.0f);
        guMtxCatF(sp58, sp18, sp18);
        guMtxF2L(sp18, &gDisplayContext->matrixStack[gMatrixListPos]);

        {
            uint32_t g[12], *nrp = g;
            NDVAL_PRIM(ND_NR_AT, 0, 0, primR, primG, primB, (data->unk_24 * unk_24) / 255);
            NDXF_PUSH(ND_NR_AT, &gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);
            NDTX_TSZ(ND_NR_AT, G_TX_RENDERTILE, data->unk_40 * 64, 0, (data->unk_40 * 64) | 0x3C, 0x007C);
            NDTX_TSZ(ND_NR_AT, 1, (lifeTime * 12), 0, ((lifeTime * 3) + 0x1F) * 4, 0x007C);
            NDCTL_CALL(ND_NR_AT, NDN(D_090010F8_3B3E88));
            NDXF_POP(ND_NR_AT);
            nd_parts_add(&pb, g);
        }
        FI_CLOSE();
    }
    nd_parts_end(&pb);
    nd_pso_alcmp(G_AC_NONE);
    nd_xf_pop(G_MTX_MODELVIEW);
}
