#include "common.h"
#include "pm_interp_fi.h" /* FLKRX8b */
#include "effects_internal.h"
#include "nd_gtab.h"
ND_PSO_DESC(pe_stars_orbiting_137, 0xfcffb3ff, 0xff65feff, 0x1e082cf0, 0x00504b50, 0x00000005, 0x00000000, 0x00000000, 0x0000005c, 1, 0, 1, 0, 0, 0, 1, 0, 4, 0, 0, 0);
#include "nd_val.h"
#include "nd_xf.h"

NDN_DECL(D_09000440_363090);
NDN_DECL(D_090004F0_363140);

NdLst D_E005E670[] = { NDN(D_090004F0_363140) };
NdLst D_E005E674[] = { NDN(D_09000440_363090) };

void stars_orbiting_init(EffectInstance* effect);
void stars_orbiting_update(EffectInstance* effect);
void stars_orbiting_render(EffectInstance* effect);
void func_E005E318(EffectInstance* effect);
void func_E005E334(EffectInstance* effect);

void stars_orbiting_main(
    s32 type,
    f32 posX,
    f32 posY,
    f32 posZ,
    f32 radius,
    s32 numStars,
    EffectInstance** outEffect
) {
    EffectBlueprint bp;
    EffectInstance* effect;
    StarsOrbitingFXData* part;
    s32 i;

    numStars++;

    bp.init = stars_orbiting_init;
    bp.update = stars_orbiting_update;
    bp.renderScene = stars_orbiting_render;
    bp.unk_00 = 0;
    bp.renderUI = func_E005E318;
    bp.effectID = EFFECT_STARS_ORBITING;

    effect = create_effect_instance(&bp);
    effect->numParts = numStars;
    part = effect->data.starsOrbiting = general_heap_malloc(numStars * sizeof(*part));
    ASSERT(effect->data.starsOrbiting != nullptr);

    mem_clear(part, numStars * sizeof(*part));

    part->type = type;
    part->pos.x = posX;
    part->pos.y = posY;
    part->pos.z = posZ;
    part->orbitRadius = 0;
    part->yaw = 0;
    part->targetRadius = radius;
    part->enabled = true;

    part++;
    for (i = 1; i < numStars; i++, part++) {
        part->pos.x = 0;
        part->pos.y = 0;
        part->pos.z = 0;
        part->roll = (i - 1) * 360 / (numStars - 1);
        part->rollSpinRate = 20.0f;
        part->pitch = 0;
        part->yaw = (i - 1) * 360 / (numStars - 1);
    }

    *outEffect = effect;
}

void stars_orbiting_init(EffectInstance* effect) {
}

void stars_orbiting_update(EffectInstance* effect) {
    StarsOrbitingFXData* part = effect->data.starsOrbiting;
    f32 radius;
    s32 i;

    if (part->enabled) {
        part->yaw++;
        part->orbitRadius += (part->targetRadius - part->orbitRadius) * 0.1;
        radius = part->orbitRadius;

        part++;
        for (i = 1; i < effect->numParts; i++, part++) {
            part->pos.x = radius * sin_deg(part->yaw);
            part->pos.z = radius * cos_deg(part->yaw) * cos_deg(part->pitch);
            part->pos.y = radius * cos_deg(part->yaw) * sin_deg(part->pitch);
            part->roll += part->rollSpinRate;
            part->pitch = 0.0f;
            part->yaw += 16;
            if (part->yaw > 360) {
                part->yaw -= 360;
            }
        }
    }
}

void stars_orbiting_render(EffectInstance* effect) {
}

void func_E005E318(EffectInstance* effect) {
    func_E005E334(effect);
}

void func_E005E334(EffectInstance* effect) {
    StarsOrbitingFXData* part = effect->data.starsOrbiting;
    Matrix4f sp18;
    Matrix4f sp58;
    Matrix4f sp98;
    s32 i;

    if (part->enabled) {
        NdLst dlist = D_E005E670[0];
        NdLst dlist2 = D_E005E674[0];

        nd_val_seg(0x09, VIRTUAL_TO_PHYSICAL(((EffectInstance*)effect)->shared->graphics));
        nd_draw_list(dlist2, ND_SELF);

        guTranslateF(sp18, part->pos.x, part->pos.y, part->pos.z);
        guRotateF(sp58, -gCameras[gCurrentCameraID].curYaw, 0.0f, 1.0f, 0.0f);
        guMtxCatF(sp58, sp18, sp98);
        guMtxF2L(sp98, &gDisplayContext->matrixStack[gMatrixListPos]);

        nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);
        nd_val_prim(0, 0, 220, 220, 40, 255);

        part++;
        for (i = 1; i < effect->numParts; i++, part++) {
            FI_OPEN("stars_orbiting_loop_131", i); /* FLKRX8b: the loop index is the sub-object key of the draws */
            guTranslateF(sp18, part->pos.x, part->pos.y, part->pos.z);
            guRotateF(sp58, part->roll, 0.0f, 0.0f, 1.0f);
            guMtxCatF(sp58, sp18, sp18);
            guMtxF2L(sp18, &gDisplayContext->matrixStack[gMatrixListPos]);

            nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);
            nd_draw_list(dlist, pe_stars_orbiting_137);
            nd_xf_pop(G_MTX_MODELVIEW);
            FI_CLOSE();
        }

        nd_xf_pop(G_MTX_MODELVIEW);
    }
}
