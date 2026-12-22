#include "common.h"
#include "pm_interp_fi.h" /* FLKRX8 */
#include "effects_internal.h"
#include "nd_gtab.h"
#include "nd_geo.h"
ND_PSO_DESC(pe_lil_oink_200, 0xfc40fe81, 0xfffff9fc, 0x1e08acf0, 0x00552078, 0x00200405, 0x00000000, 0x00000000, 0x0000007f, 1, 0, 1, 0, 0, 0, 1, 1, 3, 0, 0, 0);
#include "nd_val.h"
#include "nd_xf.h"

void lil_oink_appendGfx(void* effect);
void lil_oink_init(EffectInstance* effect);
void lil_oink_update(EffectInstance* effect);
void lil_oink_render(EffectInstance* effect);

NDN_DECL(D_09002D70_401FC0);
NDN_DECL(D_09002DD8_402028);
NDN_DECL(D_09002E70_4020C0);
NDN_DECL(D_09002E98_4020E8);
NDN_DECL(D_09002F30_402180);
NDN_DECL(D_09002FC8_402218);
NDN_DECL(D_09003060_4022B0);
NDN_DECL(D_090030F8_402348);
NDN_DECL(D_09003190_4023E0);
NDN_DECL(D_09003228_402478);
NDN_DECL(D_090032C0_402510);
NDN_DECL(D_09003358_4025A8);
NDN_DECL(D_09003370_4025C0);
NDN_DECL(D_09003388_4025D8);

NdLst lil_oink_FramesGfx[][3] = {
    [LIL_OINK_TYPE_BLACK]       { NDN(D_09003358_4025A8), NDN(D_09003370_4025C0), NDN(D_09003388_4025D8) },
    [LIL_OINK_TYPE_WHITE]       { NDN(D_09003358_4025A8), NDN(D_09003370_4025C0), NDN(D_09003388_4025D8) },
    [LIL_OINK_TYPE_PINK]        { NDN(D_09003358_4025A8), NDN(D_09003370_4025C0), NDN(D_09003388_4025D8) },
    [LIL_OINK_TYPE_PIKACHU]     { NDN(D_09003358_4025A8), NDN(D_09003370_4025C0), NDN(D_09003388_4025D8) },
    [LIL_OINK_TYPE_SHROOM]      { NDN(D_09003358_4025A8), NDN(D_09003370_4025C0), NDN(D_09003388_4025D8) },
    [LIL_OINK_TYPE_FLOWER]      { NDN(D_09003358_4025A8), NDN(D_09003370_4025C0), NDN(D_09003388_4025D8) },
    [LIL_OINK_TYPE_STAR]        { NDN(D_09003358_4025A8), NDN(D_09003370_4025C0), NDN(D_09003388_4025D8) },
    [LIL_OINK_TYPE_QUESTION]    { NDN(D_09003358_4025A8), NDN(D_09003370_4025C0), NDN(D_09003388_4025D8) },
    [LIL_OINK_TYPE_SILVER]      { NDN(D_09003358_4025A8), NDN(D_09003370_4025C0), NDN(D_09003388_4025D8) },
    [LIL_OINK_TYPE_GOLD]        { NDN(D_09003358_4025A8), NDN(D_09003370_4025C0), NDN(D_09003388_4025D8) },
};

NdLst D_E0114718[] = {
    [LIL_OINK_TYPE_BLACK]       NDN(D_09002DD8_402028),
    [LIL_OINK_TYPE_WHITE]       NDN(D_09002E70_4020C0),
    [LIL_OINK_TYPE_PINK]        NDN(D_09002E98_4020E8),
    [LIL_OINK_TYPE_PIKACHU]     NDN(D_09002F30_402180),
    [LIL_OINK_TYPE_SHROOM]      NDN(D_09002FC8_402218),
    [LIL_OINK_TYPE_FLOWER]      NDN(D_09003060_4022B0),
    [LIL_OINK_TYPE_STAR]        NDN(D_090030F8_402348),
    [LIL_OINK_TYPE_QUESTION]    NDN(D_09003190_4023E0),
    [LIL_OINK_TYPE_SILVER]      NDN(D_09003228_402478),
    [LIL_OINK_TYPE_GOLD]        NDN(D_090032C0_402510)
};

s8 lil_oink_AnimateGfxSelect[] = { 1, 2, 1, 0 };

EffectInstance* lil_oink_main(s32 arg0, f32 arg1, f32 arg2, f32 arg3, f32 arg4, s32 arg5) {
    EffectBlueprint bp;
    EffectInstance* effect;
    LilOinkFXData* data;
    s32 numParts = 1;
    s32 i;

    bp.unk_00 = 0;
    bp.init = lil_oink_init;
    bp.update = lil_oink_update;
    bp.renderScene = lil_oink_render;
    bp.renderUI = nullptr;
    bp.effectID = EFFECT_LIL_OINK;

    effect = create_effect_instance(&bp);
    effect->numParts = numParts;
    data = effect->data.lilOink = general_heap_malloc(numParts * sizeof(*data));
    ASSERT(data != nullptr);

    data->lifetime = 0;
    data->timeLeft = 1000;

    for (i = 0; i < MAX_LIL_OINKS; i++) {
        data->x[i] = 0.0f;
        data->y[i] = 0.0f;
        data->z[i] = 0.0f;
        data->rot[i] = 0.0f;
        data->flags[i] = 0;
        data->anim[i] = LIL_OINK_ANIM_1;
        data->gfxFrame[i] = 1;
        data->jumpOffset[i] = 0.0f;
        data->animTime[i] = 0;
    }

    return effect;
}

void lil_oink_init(EffectInstance* effect) {
}

void lil_oink_update(EffectInstance* effect) {
    LilOinkFXData* data = effect->data.lilOink;
    s32 i;

    data->lifetime++;

    for (i = 0; i < MAX_LIL_OINKS; i++) {
        s32 time = data->animTime[i];
        s32 animDone = false;

        switch (data->anim[i]) {
            case LIL_OINK_ANIM_0:
                animDone = true;
                break;
            case LIL_OINK_ANIM_1:
                data->gfxFrame[i] = 1;
                animDone = true;
                break;
            case LIL_OINK_ANIM_3:
                data->gfxFrame[i] = lil_oink_AnimateGfxSelect[time % ARRAY_COUNT(lil_oink_AnimateGfxSelect)];
                data->rot[i] = data->rot[i] + sin_deg(time * 10);
                if (time >= 36) {
                    animDone = true;
                    data->animTime[i] = 0;
                }
                break;
            case LIL_OINK_ANIM_2:
                data->gfxFrame[i] = lil_oink_AnimateGfxSelect[time % ARRAY_COUNT(lil_oink_AnimateGfxSelect)];
                data->jumpOffset[i] = sin_deg(time * 20) * 2.0f;
                animDone = true;
                if (time >= 9) {
                    data->jumpOffset[i] = 0.0f;
                    data->animTime[i] = 0;
                }
                break;
            case LIL_OINK_ANIM_4:
                data->gfxFrame[i] = lil_oink_AnimateGfxSelect[time % ARRAY_COUNT(lil_oink_AnimateGfxSelect)];
                data->jumpOffset[i] = sin_deg(time * 20) * 4.0f;
                if (!(time < 9)) {
                    animDone = true;
                    data->jumpOffset[i] = 0.0f;
                    data->animTime[i] = 0;
                }
                break;
            case LIL_OINK_ANIM_5:
            default:
                data->gfxFrame[i] = lil_oink_AnimateGfxSelect[time % ARRAY_COUNT(lil_oink_AnimateGfxSelect)];
                data->jumpOffset[i] = sin_deg(time * 5) * 12.0f;
                if (!(time < 36)) {
                    animDone = true;
                    data->jumpOffset[i] = 0.0f;
                    data->animTime[i] = 0;
                }
                break;
        }
        data->animTime[i]++;
        if (animDone) {
            if (data->flags[i] & LIL_OINK_FLAG_ANIM_CHANGED) {
                data->flags[i] &= ~LIL_OINK_FLAG_ANIM_CHANGED;
                data->animTime[i] = 0;
                data->anim[i] = data->nextAnim[i];
            }
        }
    }
}

void lil_oink_render(EffectInstance* effect) {
    RenderTask renderTask;
    RenderTask* retTask;

    renderTask.appendGfx = lil_oink_appendGfx;
    renderTask.appendGfxArg = effect;
    renderTask.dist = 10;
    renderTask.renderMode = RENDER_MODE_CLOUD_NO_ZCMP;

    retTask = queue_render_task(&renderTask);
    retTask->renderMode |= RENDER_TASK_FLAG_REFLECT_FLOOR;
}

void lil_oink_appendGfx(void* effect) {
    Matrix4f mtxTransform;
    EffectInstance* eff = effect;
    LilOinkFXData* data = eff->data.lilOink;
    s32 angle = data->lifetime * 30;
    s32 i;

    nd_val_seg(0x9, VIRTUAL_TO_PHYSICAL(eff->shared->graphics));

    nd_draw_list(NDN(D_09002D70_401FC0), ND_SELF);
    nd_lit_lookat(&gDisplayContext->lookAt);

    for (i = 0; i < MAX_LIL_OINKS; i++) {
        FI_OPEN("lil_oink_part_188", i); /* FLKRX8: the part index is the sub-object key of the draw */
        if (data->flags[i] & LIL_OINK_FLAG_VISIBLE) {
            guPositionF(mtxTransform, 0.0f, 180.0f - data->rot[i], 0.0f, 1.0f,
                             data->x[i], data->y[i] + data->jumpOffset[i], data->z[i]);
            guMtxF2L(mtxTransform, &gDisplayContext->matrixStack[gMatrixListPos]);

            nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
            nd_draw_list(D_E0114718[data->type[i]], ND_SELF);
            if (data->type[i] == LIL_OINK_TYPE_SILVER || data->type[i] == LIL_OINK_TYPE_GOLD) {
                f32 shineVariation = sin_deg(angle) * 63.0f;
                s8 primColor = shineVariation + 63.0f;

                nd_val_prim(0, 0, primColor, primColor, primColor, 0);
            }
            nd_draw_list(lil_oink_FramesGfx[data->type[i]][data->gfxFrame[i]], pe_lil_oink_200);
            nd_xf_pop(G_MTX_MODELVIEW);
        }
        angle += 20;
        FI_CLOSE();
    }
}
