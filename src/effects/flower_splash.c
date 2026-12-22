#include "common.h"
#include "nd_gtab.h"
#include "effects_internal.h"
#include "pm_interp_fi.h"
#include "nd_val.h"
#include "nd_xf.h"

NDN_DECL(D_09000E08_32DCC8);

void flower_splash_init(EffectInstance* effect);
void flower_splash_update(EffectInstance* effect);
void flower_splash_render(EffectInstance* effect);
void flower_splash_appendGfx(void* effect);

void flower_splash_update_part_transform(FlowerFXData* effect) {
    Matrix4f transformMtx;
    Matrix4f tempMtx;

    guRotateF(transformMtx, effect->rot.x, 1.0f, 0.0f, 0.0f);
    guRotateF(tempMtx, effect->rot.z, 0.0f, 0.0f, 1.0f);
    guMtxCatF(tempMtx, transformMtx, transformMtx);
    guRotateF(tempMtx, effect->rot.y, 0.0f, 1.0f, 0.0f);
    guMtxCatF(transformMtx, tempMtx, transformMtx);
    guScaleF(tempMtx, effect->scale.x, effect->scale.y, effect->scale.z);
    guMtxCatF(tempMtx, transformMtx, transformMtx);
    guTranslateF(tempMtx, effect->pos.x, effect->pos.y, effect->pos.z);
    guMtxCatF(transformMtx, tempMtx, transformMtx);
    FI_OPEN("flower_part", effect->serial); /* FLKRX4: the part serial, not its address */
    guMtxF2L(transformMtx, &effect->transformMtx);
    FI_CLOSE();
}

void flower_splash_update_part(FlowerFXData* effect) {
    effect->velScaleA *= 0.85;
    effect->pos.x += effect->velScaleA * effect->vel.x;
    effect->integrator[2] += effect->integrator[3];
    effect->integrator[1] += effect->integrator[2];
    effect->integrator[0] += effect->integrator[1];
    effect->pos.y += effect->integrator[0];
    effect->pos.z += effect->velScaleA * effect->vel.z;

    if (effect->integrator[0] < 0.0f) {
        effect->integrator[2] = 0.004f;
    }

    effect->rot.x -= 1.0f;
    if (effect->rot.x < -100.0f) {
        effect->rot.x = -100.0f;
    }
}

void flower_splash_main(f32 posX, f32 posY, f32 posZ, f32 angle) {
    EffectBlueprint bp;
    EffectInstance* effect;
    FlowerFXData* part;
    s32 numParts = 5;
    f32 partAngle;
    s32 i;

    bp.init = flower_splash_init;
    bp.update = flower_splash_update;
    bp.renderScene = flower_splash_render;
    bp.unk_00 = 0;
    bp.renderUI = nullptr;
    bp.effectID = EFFECT_FLOWER_SPLASH;

    effect = create_effect_instance(&bp);
    effect->numParts = numParts;

    part = effect->data.flowerSplash = general_heap_malloc(numParts * sizeof(*part));
    ASSERT(effect->data.flowerSplash != nullptr);

    mem_clear(part, numParts * sizeof(*part));

    for (i = 0; i < numParts; i++, part++) {
        part->serial = pm_interp_serial(); /* FLKRX4 */
        part->alive = true;
        part->rot.y = angle + (i * 72);
        part->velScaleB = 0.29999998f;
        part->visibilityAmt = 0.0f;
        part->unk_7C = 0.0f;

        part->pos.x = posX;
        part->pos.y = posY;
        part->pos.z = posZ;

        part->scale.x = 1.0f;
        part->scale.y = 1.0f;
        part->scale.z = 1.0f;

        part->primAlpha = 255;
        part->timeLeft = 60;

        part->rot.x = 0.0f;
        part->rot.z = 0.0f;

        part->integrator[0] = 1.75f;
        part->integrator[1] = -0.08f;
        part->integrator[2] = 0.0f;
        part->integrator[3] = 0.0f;

        part->velScaleA = -3.9f;
        partAngle = clamp_angle(part->rot.y);
        part->vel.x = sin_deg(partAngle);
        part->vel.z = cos_deg(partAngle);
    }
}

void flower_splash_init(EffectInstance* effect) {
}

void flower_splash_update(EffectInstance* effect) {
    FlowerFXData* data = effect->data.flowerSplash;
    s32 anyAlive = false;
    s32 i;

    for (i = 0; i < effect->numParts; i++, data++) {
        FI_OPEN("flower_splash_loop_117", i); /* FLKRX8b: the loop index is the sub-object key of the draws */
        if (data->alive) {
            data->timeLeft--;
            if (data->timeLeft <= 0) {
                data->alive = false;
            } else {
                anyAlive = true;
                flower_splash_update_part(data);
                flower_splash_update_part_transform(data);
            }
        }
        FI_CLOSE();
    }

    if (!anyAlive) {
        remove_effect(effect);
    }
}

void flower_splash_render(EffectInstance* effect) {
    RenderTask renderTask;
    RenderTask* retTask;

    renderTask.appendGfx = flower_splash_appendGfx;
    renderTask.appendGfxArg = effect;
    renderTask.dist = 0;
    renderTask.renderMode = RENDER_MODE_PASS_THROUGH;

    retTask = queue_render_task(&renderTask);
    retTask->renderMode |= RENDER_TASK_FLAG_REFLECT_FLOOR;
}

void flower_splash_dispose(EffectInstance* effect) {
    remove_effect(effect);
}

void flower_splash_appendGfx(void* effect) {
    EffectInstance* effectTemp = effect;
    FlowerFXData* data = effectTemp->data.flowerSplash;
    s32 i;

    nd_val_seg(0x09, VIRTUAL_TO_PHYSICAL(effectTemp->shared->graphics));

    for (i = 0; i < effectTemp->numParts; i++, data++) {
        FI_OPEN("flower_splash_part_159", i); /* FLKRX8: the part index is the sub-object key of the draw */
        if (data->alive) {
            NdLst dlist = NDN(D_09000E08_32DCC8);

            pm_interp_copy(&gDisplayContext->matrixStack[gMatrixListPos], &data->transformMtx);

            nd_val_prim(0, 0, 112, 96, 24, data->primAlpha);
            nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);
            nd_draw_list(dlist, ND_SELF);
            nd_xf_pop(G_MTX_MODELVIEW);
        }
        FI_CLOSE();
    }
}
