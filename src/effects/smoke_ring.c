#include "common.h"
#include "pm_interp_fi.h" /* FLKRX8b */
#include "effects_internal.h"
#include "nd_gtab.h"
ND_PSO_DESC(pe_smoke_ring_169, 0xfcffabff, 0xff0d92ff, 0x1e182cf0, 0x0c184b50, 0x00200005, 0x00000000, 0x00000000, 0x00000000, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0);
#include "nd_val.h"
#include "nd_xf.h"

NDN_DECL(D_09002950_32B7F0);
NDN_DECL(D_09002B40_32B9E0);
NDN_DECL(D_09002B60_32BA00);

s8 D_E002E740[] = {
    0,  1, 2, 26,  3, 27,  4,  28,
    5, 29, 6, 22, 38, 71, 87, 103, -1
};

s8* D_E002E754[] = { D_E002E740 };

void smoke_ring_init(EffectInstance* effect);
void smoke_ring_update(EffectInstance* effect);
void smoke_ring_render(EffectInstance* effect);
void smoke_ring_appendGfx(void* effect);

void smoke_ring_main(s32 arg0, f32 arg1, f32 arg2, f32 arg3) {
    EffectBlueprint bp;
    EffectBlueprint* bpPtr = &bp;
    EffectInstance* effect;
    SmokeRingFXData* part;
    s32 numParts;
    f32 factor;
    s32 i;

    switch (arg0) {
        case 0:
            numParts = 7;
            factor = 14.0f;
            break;
        case 1:
            numParts = 9;
            factor = 28.0f;
            break;
        default:
            numParts = 11;
            factor = 42.0f;
            break;
    }

    bpPtr->init = smoke_ring_init;
    bpPtr->update = smoke_ring_update;
    bpPtr->renderScene = smoke_ring_render;
    bpPtr->unk_00 = 0;
    bpPtr->renderUI = nullptr;
    bpPtr->effectID = EFFECT_SMOKE_RING;

    effect = create_effect_instance(bpPtr);
    effect->numParts = numParts;
    part = effect->data.smokeRing = general_heap_malloc(numParts * sizeof(*part));
    ASSERT(effect->data.smokeRing != nullptr);

    mem_clear(part, numParts * sizeof(*part));

    part->unk_38 = 0;
    part->unk_3C = 0;
    part->unk_00 = arg0;
    part->unk_04 = arg1;
    part->unk_08 = arg2;
    part->unk_0C = arg3;

    part++;
    for (i = 1; i < numParts; i++, part++) {
        f32 angle = (i - 1) * 360 / (numParts - 1);

        part->unk_10 = -3.0f;
        part->unk_14 = 0.19999999f;
        part->unk_18 = 0;
        part->unk_1C = 0;
        part->unk_20 = 1.75f;
        part->unk_24 = -0.16f;
        part->unk_28 = 0;
        part->unk_2C = 0;
        part->unk_04 = -sin_deg(angle) * factor;
        part->unk_08 = -cos_deg(angle) * factor;
        part->unk_0C = 0;
        part->unk_30 = sin_deg(angle);
        part->unk_34 = cos_deg(angle);
    }
}

void smoke_ring_init(EffectInstance* effect) {
}

void smoke_ring_update(EffectInstance* effect) {
    SmokeRingFXData* part = effect->data.smokeRing;
    s32 i;

    part->unk_40 = D_E002E754[part->unk_38][part->unk_3C++];

    if (part->unk_40 < 0) {
        remove_effect(effect);
        return;
    }

    part++;
    for (i = 1; i < effect->numParts; i++, part++) {
        part->unk_18 += part->unk_1C;
        part->unk_14 += part->unk_18;
        part->unk_10 += part->unk_14;
        part->unk_04 += part->unk_10 * part->unk_30;
        part->unk_08 += part->unk_10 * part->unk_34;
    }
}

void smoke_ring_render(EffectInstance* effect) {
    RenderTask renderTask;
    RenderTask* retTask;

    renderTask.appendGfx = smoke_ring_appendGfx;
    renderTask.appendGfxArg = effect;
    renderTask.dist = 0;
    renderTask.renderMode = RENDER_MODE_PASS_THROUGH;

    retTask = queue_render_task(&renderTask);
}

void smoke_ring_appendGfx(void* effect) {
    SmokeRingFXData* part = ((EffectInstance*)effect)->data.smokeRing;
    s32 temp_s5 = part->unk_40 & 7;
    s32 envAlpha = (part->unk_40 & 0x38) * 4;
    s32 spD8 = part->unk_40 & 0x40;
    s32 temp_a3;
    NdLst dlist;
    Matrix4f sp18;
    Matrix4f sp58;
    Matrix4f sp98;
    s32 i;

    if (part->unk_00 != 0) {
        dlist = NDN(D_09002B60_32BA00);
    } else {
        dlist = NDN(D_09002B40_32B9E0);
    }

    nd_val_seg(0x09, VIRTUAL_TO_PHYSICAL(((EffectInstance*)effect)->shared->graphics));
    nd_draw_list(NDN(D_09002950_32B7F0), ND_SELF);

    guTranslateF(sp18, part->unk_04, part->unk_08, part->unk_0C);
    guRotateF(sp58, -gCameras[gCurrentCameraID].curYaw, 0.0f, 1.0f, 0.0f);
    guMtxCatF(sp58, sp18, sp98);
    guMtxF2L(sp98, &gDisplayContext->matrixStack[gMatrixListPos]);

    nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);
    nd_val_prim(0, 0, 238, 220, 215, 160);
    nd_val_env(0, 0, 0, envAlpha);
    nd_val_tile_size(G_TX_RENDERTILE, (temp_s5 * 32       ) * 4, 0, (temp_s5 * 32 + 0x1F) * 4, 31 * 4);

    temp_a3 = temp_s5 * 32 + 32;

    if (spD8 != 0) {
        nd_val_tile_size(1, (temp_a3     ) * 4, 32 * 4, (temp_a3 + 31) * 4, 63 * 4);
    } else {
        nd_val_tile_size(1, (temp_a3     ) * 4, 0, (temp_a3 + 31) * 4, 31 * 4);
    }

    part++;
    for (i = 1; i < ((EffectInstance*)effect)->numParts; i++, part++) {
        FI_OPEN("smoke_ring_loop_165", i); /* FLKRX8b: the loop index is the sub-object key of the draws */
        guTranslateF(sp18, part->unk_04, part->unk_08, part->unk_0C);
        guMtxF2L(sp18, &gDisplayContext->matrixStack[gMatrixListPos]);

        nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);
        nd_draw_list(dlist, pe_smoke_ring_169);
        nd_xf_pop(G_MTX_MODELVIEW);
        FI_CLOSE();
    }

    nd_xf_pop(G_MTX_MODELVIEW);
}
