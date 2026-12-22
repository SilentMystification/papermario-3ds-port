#include "common.h"
#include "pm_interp_fi.h" /* FLKRX8 */
#include "effects_internal.h"
#include "nd_gtab.h"
#include "nd_tx.h"
/* OUTLINEA: oml alpha compare (bits 0-1) G_AC_THRESHOLD; was G_AC_NONE (0x50), so the IA texel alpha 0 drew as an opaque box. Decode: cyc 1CYCLE (omh bits 20-21 = 0), rm Z_CMP|IM_RD|CVG_DST_SAVE|ZMODE_XLU|FORCE_BL, no CVG_X_ALPHA. */
ND_PSO_DESC(pe_got_item_outline_166, 0xfc309661, 0x552eff7f, 0x1e082cf0, 0x00504b51, 0x00200005, 0x00000000, 0x00000000, 0x00000000, 1, 0, 1, 0, 0, 0, 1, 0, 5, 0, 0, 0);
#include "nd_val.h"
#include "nd_xf.h"

extern IMG_BIN D_09000000_345B40[][0x1000];
extern IMG_BIN D_09004000_349B40[][0x1000];
NDN_DECL(D_09008100_34DC40);
NDN_DECL(D_09008170_34DCB0);
NDN_DECL(D_09008190_34DCD0);
NDN_DECL(D_090081A8_34DCE8);
NDN_DECL(D_090081C0_34DD00);

NdLst D_E0036630[] = {
    NDN(D_09008170_34DCB0), NDN(D_09008190_34DCD0), NDN(D_090081A8_34DCE8), NDN(D_090081C0_34DD00)
};

u8 AnimScaleIn[]  = {  60, 120, 140, 147, 149, 150 };
u8 AnimScaleOut[] = { 150, 150, 150, 150, 150, 150 };

void got_item_outline_init(EffectInstance* effect);
void got_item_outline_update(EffectInstance* effect);
void got_item_outline_render(EffectInstance* effect);
void got_item_outline_appendGfx(void* effect);

void got_item_outline_main(
    s32 type,
    f32 posX,
    f32 posY,
    f32 posZ,
    f32 arg4,
    EffectInstance** outEffect
) {
    EffectBlueprint bp;
    EffectInstance* effect;
    GotItemOutlineFXData* data;
    s32 numParts = 1;

    bp.init = got_item_outline_init;
    bp.update = got_item_outline_update;
    bp.renderScene = got_item_outline_render;
    bp.unk_00 = 0;
    bp.renderUI = nullptr;
    bp.effectID = EFFECT_GOT_ITEM_OUTLINE;

    effect = create_effect_instance(&bp);
    effect->numParts = numParts;
    data = effect->data.gotItemOutline = general_heap_malloc(numParts * sizeof(*data));
    ASSERT(effect->data.gotItemOutline != nullptr);

    data->timeLeft = 100;
    data->type = type;
    data->lifetime = 0;
    data->pos.x = posX;
    data->pos.y = posY;
    data->pos.z = posZ;
    data->alpha = 255;

    *outEffect = effect;
}

void got_item_outline_init(EffectInstance* effect) {
}

void got_item_outline_update(EffectInstance* effect) {
    GotItemOutlineFXData* data = effect->data.gotItemOutline;
    s32 time;

    if (data->timeLeft < 100) {
        data->timeLeft--;
        if (data->timeLeft < 0) {
            remove_effect(effect);
            return;
        }
    }

    data->lifetime++;
    time = data->lifetime;

    if (data->timeLeft < 6) {
        data->scale = AnimScaleOut[5 - data->timeLeft] / 150.0f;
        data->alpha /= 2;
    } else {
        if (time < 7) {
            data->scale = AnimScaleIn[time - 1] / 150.0f;
        } else {
            data->scale = 1.0f;
        }

        if (time >= 7) {
            data->lifetime = 7;
        }
    }
}

void got_item_outline_render(EffectInstance* effect) {
    RenderTask renderTask;
    RenderTask* retTask;

    renderTask.appendGfx = got_item_outline_appendGfx;
    renderTask.appendGfxArg = effect;
    renderTask.dist = 0;
    renderTask.renderMode = RENDER_MODE_CLOUD_NO_ZCMP;

    retTask = queue_render_task(&renderTask);
    retTask->renderMode |= RENDER_TASK_FLAG_REFLECT_FLOOR;
}

void func_E003621C(void) {
}

void got_item_outline_appendGfx(void* effect) {
    GotItemOutlineFXData* data = ((EffectInstance*)effect)->data.gotItemOutline;
    s32 type = data->type;
    f32 scale = data->scale;
    Matrix4f mtxTransform;
    Matrix4f mtxTemp;
    s32 i;

    if (scale != 0.0f) {
        nd_val_seg(0x09, VIRTUAL_TO_PHYSICAL(((EffectInstance*)effect)->shared->graphics));
        nd_draw_list(NDN(D_09008100_34DC40), ND_SELF);

        if (type == 0) {
            nd_val_prim(0, 0, 255, 255, 255, data->alpha);
            nd_val_env(0, 0, 0, 255);
        } else {
            nd_val_prim(0, 0, 255, 255, 255, data->alpha);
            nd_val_env(255, 255, 0, 255);
        }

        guTranslateF(mtxTransform, data->pos.x, data->pos.y, data->pos.z);
        guRotateF(mtxTemp, -gCameras[gCurrentCameraID].curYaw, 0.0f, 1.0f, 0.0f);
        guMtxCatF(mtxTemp, mtxTransform, mtxTransform);
        guTranslateF(mtxTemp, 0.0f, 0.0f, -2.0f);
        guMtxCatF(mtxTemp, mtxTransform, mtxTransform);

        scale *= 0.6;

        guScaleF(mtxTemp, scale, scale, 1.0f);
        guMtxCatF(mtxTemp, mtxTransform, mtxTransform);
        guMtxF2L(mtxTransform, &gDisplayContext->matrixStack[gMatrixListPos]);

        nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_LOAD | G_MTX_MODELVIEW);

        for (i = 0; i < 4; i++) {
            FI_OPEN("got_item_outline_part_150", i); /* FLKRX8: the part index is the sub-object key of the draw */
            IMG_PTR img;

            if (type == 0) {
                img = D_09000000_345B40[i];
            } else {
                img = D_09004000_349B40[i];
            }

            nd_tex_img(G_IM_FMT_IA, G_IM_SIZ_8b, 128, img);
            nd_tex_tile(G_IM_FMT_IA, G_IM_SIZ_8b, 16, 0, G_TX_LOADTILE, 0, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD);
            nd_tex_ldtile(G_TX_LOADTILE, 0, 0, 508, 124);
            nd_tex_tile(G_IM_FMT_IA, G_IM_SIZ_8b, 16, 0, G_TX_RENDERTILE, 0, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOLOD);
            nd_val_tile_size(G_TX_RENDERTILE, 0, 0, 508, 124);
            nd_draw_list(D_E0036630[i], pe_got_item_outline_166);
            FI_CLOSE();
        }

        nd_xf_pop(G_MTX_MODELVIEW);
    }
}
