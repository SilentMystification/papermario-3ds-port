#include "common.h"
#include "pm_interp_fi.h" /* FLKRX8 */
#include "effects_internal.h"
#include "nd_gtab.h"
#include "nd_val.h"
#include "nd_xf.h"
#include "nd_geo.h"

typedef struct UnkStruct {
    /* 0x00 */ u8 unk_00;
    /* 0x01 */ u8 unk_01;
    /* 0x02 */ u8 unk_02;
    /* 0x03 */ u8 unk_03;
    /* 0x04 */ NdLst unk_04;
    /* 0x08 */ NdLst unk_08;
} UnkStruct; // size = 0xC

NDN_DECL(D_09001080_33AFE0);
NDN_DECL(D_09001128_33B088);
NDN_DECL(D_09001150_33B0B0);
NDN_DECL(D_09001178_33B0D8);
NDN_DECL(D_090011A0_33B100);
NDN_DECL(D_090011C8_33B128);
NDN_DECL(D_090011F0_33B150);

UnkStruct D_E0024CC0[] = {
    {   0, 255, 208,  26, NDN(D_09001128_33B088), NDN(D_090011A0_33B100) },
    { 120,  77, 208, 254, NDN(D_09001150_33B0B0), NDN(D_090011C8_33B128) },
    { 240, 254,  76, 110, NDN(D_09001178_33B0D8), NDN(D_090011F0_33B150) }
};

void shape_spell_appendGfx(void* effect);
void shape_spell_init(EffectInstance* effect);
void shape_spell_update(EffectInstance* effect);
void shape_spell_render(EffectInstance* effect);

EffectInstance* shape_spell_main(s32 isChild, f32 x, f32 y, f32 z, f32 arg4, f32 arg5, f32 arg6, s32 arg7) {
    EffectBlueprint bp;
    EffectBlueprint* bpPtr = &bp;
    EffectInstance* effect;
    ShapeSpellFXData* part;
    s32 numParts = 1;

    bp.init = shape_spell_init;
    bp.update = shape_spell_update;
    bp.renderScene = shape_spell_render;
    bp.unk_00 = 0;
    bp.renderUI = nullptr;
    bp.effectID = EFFECT_SHAPE_SPELL;

    effect = create_effect_instance(bpPtr);
    effect->numParts = numParts;
    part = effect->data.shapeSpell = general_heap_malloc(numParts * sizeof(*part));

    ASSERT(effect->data.shapeSpell != nullptr);

    part->unk_2C = 0;
    part->isChild = isChild;
    part->unk_34 = 255;
    part->pos.x = x;
    part->pos.y = y;
    part->pos.z = z;
    part->unk_28 = 1.0f;
    if (!isChild) {
        part->unk_10 = 0;
        part->unk_14 = 0.0f;
        part->unk_18 = 0.0f;
        part->timeLeft = arg7;
        part->unk_1C = (arg4 - x) * (1.0f / arg7);
        part->unk_20 = (arg5 - y) * (1.0f / arg7);
        part->unk_24 = (arg6 - z) * (1.0f / arg7);
    } else {
        part->unk_10 = 29.f;
        part->unk_14 = 0.0f;
        part->unk_18 = 0.0f;
        part->unk_1C = 6.2f;
        part->unk_20 = 0.0f;
        part->unk_24 = 0.0f;
        part->timeLeft = 24;
    }

    return effect;
}

void shape_spell_init(EffectInstance* effect) {
}

void shape_spell_update(EffectInstance* effect) {
    s32 flags = effect->flags;
    ShapeSpellFXData* part = effect->data.shapeSpell;
    s32 isChild;

    if (flags & FX_INSTANCE_FLAG_DISMISS) {
        effect->flags = flags & ~FX_INSTANCE_FLAG_DISMISS;
        part->timeLeft = 0;
    }

    part->timeLeft--;
    part->unk_2C++;

    if (part->timeLeft < 0) {
        remove_effect(effect);
        return;
    }

    isChild = part->isChild;

    if (!isChild && part->timeLeft == 0) {
        { extern void pm_fspk_mark(const char* what); pm_fspk_mark("shape_spell hit"); } /* MAGI: the spell reaches its target */
        ShapeSpellFXData* newPart = shape_spell_main(
            1,
            part->pos.x + part->unk_10,
            part->pos.y + part->unk_14,
            part->pos.z + part->unk_18,
            0.0f, 0.0f, 0.0f, 0x18
        )->data.shapeSpell;
        newPart->unk_28 = part->unk_28;
    }

    if (isChild == true) {
        part->unk_34 = part->unk_34 * 0.9;
        part->unk_1C = part->unk_1C * 0.83;
    }
    part->unk_10 += part->unk_1C;
    part->unk_14 += part->unk_20;
    part->unk_18 += part->unk_24;
}

void shape_spell_render(EffectInstance* effect) {
    RenderTask renderTask;
    RenderTask* retTask;

    renderTask.appendGfx = shape_spell_appendGfx;
    renderTask.appendGfxArg = effect;
    renderTask.dist = 0;
    renderTask.renderMode = RENDER_MODE_CLOUD_NO_ZCMP;

    retTask = queue_render_task(&renderTask);
    retTask->renderMode |= RENDER_TASK_FLAG_REFLECT_FLOOR;
}

s32 func_E0024324(s32 arg0, s32 arg1) {
    s32 frameCounter = gGameStatusPtr->frameCounter * 32;

    return (f32)((sin_deg(frameCounter + arg1) * (255 - arg0) + (255 - arg0)) * 0.5 + arg0);
}

s32 func_E00243BC(s32 arg0, s32 arg1) {
    s32 frameCounter = gGameStatusPtr->frameCounter * 32;

    arg1 += 180;

    return (f32)((sin_deg(frameCounter + arg1) * -arg0 + -arg0) * 0.5 + arg0);
}

/* MAGI: the 3DS draws the spell as 9 batches (one per trail step i and colour j) instead of one draw per quad. The N64 list gave every quad
 * its own matrix (12 copies x 3 steps x 3 colours = 108 quads of the hit burst, 9 for the flying spell), and every matrix is its own draw on
 * the port. Here the quad corners go through the same float matrices on the CPU (T_j, then A_i, then the copy rotation R_k, row vectors as
 * guMtxCatF), are stored 32x in s16, and one matrix (the effect position, then 1/32) draws them. Per batch: the colour and tile window of
 * the old per-quad list, one vertex load (4 x copies) and the triangles. Draw order: step i, then colour j, then copy k (the N64 order
 * was k, i, j); the trail steps keep their order within each copy. */
#define SHAPE_SPELL_FIX 32.0f
static const u16 shape_spell_ult[3] = { 0x0400, 0x0300, 0x0200 }; /* the SetTileSize ult of D_09001128/D_090011A0 (j 0), 1150/11C8 (j 1), 1178/11F0 (j 2); lrt = ult + 0x100 */
static s16 shape_spell_fix(f32 v) {
    v *= SHAPE_SPELL_FIX;
    return (s16)(v >= 0.0f ? v + 0.5f : v - 0.5f);
}
void shape_spell_appendGfx(void* effect) {
    ShapeSpellFXData* data = ((EffectInstance*)effect)->data.shapeSpell;
    s32 isChild = data->isChild;
    f32 unk_28 = data->unk_28;
    f32 unk_10 = data->unk_10;
    f32 unk_14 = data->unk_14;
    f32 unk_18 = data->unk_18;
    s32 timeLeft = data->timeLeft;
    s32 ncopy = isChild ? 12 : 1;
    f32 half = isChild ? 10.0f : 15.0f; /* D_09001040 (child) and D_09001000 (flying) corners */
    f32 angle, factor, yawIn, yawOut;
    Matrix4f mA, mT, mL, mR[12];
    f32 corner[3][3][4][3]; /* step i, colour j, corner: position after T_j and A_i */
    Vtx* vbuf;
    s32 i, j, k, c;
    static const s16 cx[4] = { -1, 1, 1, -1 }, cy[4] = { -1, -1, 1, 1 };
    static const s16 ct[4][2] = { { 0, 2048 }, { 2048, 2048 }, { 2048, 0 }, { 0, 0 } };
    static const u8 cc[4] = { 0, 127, 255, 127 };

    if (!isChild) {
        angle = timeLeft * 35;
        factor = 9.0f;
        yawIn = -gCameras[gCurrentCameraID].curYaw;
        yawOut = 0.0f;
    } else {
        angle = timeLeft * 25;
        factor = 6.0f;
        yawIn = 0.0f;
        yawOut = -gCameras[gCurrentCameraID].curYaw;
        unk_10 *= unk_28;
    }
    for (i = 0; i < 3; i++) {
        FI_OPEN("shape_spell_part_198", i); /* FLKRX8: the part index is the sub-object key of the draw */
        if (i > 0) {
            if (!isChild) {
                angle -= 70.0f;
                unk_10 -= 2.0f * data->unk_1C;
                unk_14 -= 2.0f * data->unk_20;
                unk_18 -= 2.0f * data->unk_24;
            } else {
                angle -= 50.0f;
                unk_10 -= data->unk_1C * (100.0 / 83) * 2.0;
            }
        }
        guPositionF(mA, 0.0f, yawIn, 0.0f, unk_28, unk_10, unk_14, unk_18);
        for (j = 0; j < 3; j++) {
            FI_OPEN("shape_spell_loop_213", j); /* FLKRX8b: the loop index is the sub-object key of the draws */
            guTranslateF(mT, sin_deg(angle) * factor, cos_deg(angle) * factor, 0.0f);
            angle += 120.0f;
            guMtxCatF(mT, mA, mL);
            for (c = 0; c < 4; c++) {
                guMtxXFMF(mL, cx[c] * half, cy[c] * half, 0.0f, &corner[i][j][c][0], &corner[i][j][c][1], &corner[i][j][c][2]);
            }
            FI_CLOSE();
        }
        angle -= 120.0f; /* the N64 loop adds 120 twice per step (none after the third T_j); the loop above adds it three times */
        FI_CLOSE();
    }
    for (k = 0; k < ncopy; k++) {
        FI_OPEN("shape_spell_loop_224", k); /* FLKRX8b: the loop index is the sub-object key of the draws */
        if (isChild) {
            guRotateF(mR[k], 30.0f * (k + 1), 0.0f, 0.0f, 1.0f);
        } else {
            guMtxIdentF(mR[k]);
        }
        FI_CLOSE();
    }

    vbuf = (Vtx*) nd_rec_data(9 * 4 * ncopy * sizeof(Vtx)); /* DIRECT D6c: the vertex buffer is stream data */
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            Vtx* v = vbuf + (i * 3 + j) * 4 * ncopy;
            for (k = 0; k < ncopy; k++) {
                for (c = 0; c < 4; c++, v++) {
                    f32 ox, oy, oz;
                    guMtxXFMF(mR[k], corner[i][j][c][0], corner[i][j][c][1], corner[i][j][c][2], &ox, &oy, &oz);
                    v->v.ob[0] = shape_spell_fix(ox);
                    v->v.ob[1] = shape_spell_fix(oy);
                    v->v.ob[2] = shape_spell_fix(oz);
                    v->v.flag = 0;
                    v->v.tc[0] = ct[c][0];
                    v->v.tc[1] = ct[c][1];
                    v->v.cn[0] = v->v.cn[1] = v->v.cn[2] = cc[c];
                    v->v.cn[3] = 255;
                }
            }
        }
    }

    nd_val_seg(0x09, VIRTUAL_TO_PHYSICAL(((EffectInstance*)effect)->shared->graphics));
    nd_draw_list(NDN(D_09001080_33AFE0), ND_SELF);

    guPositionF(mL, 0.0f, yawOut, 0.0f, 1.0f, data->pos.x, data->pos.y, data->pos.z);
    guMtxF2L(mL, &gDisplayContext->matrixStack[gMatrixListPos]);
    nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);
    guScaleF(mL, 1.0f / SHAPE_SPELL_FIX, 1.0f / SHAPE_SPELL_FIX, 1.0f / SHAPE_SPELL_FIX);
    guMtxF2L(mL, &gDisplayContext->matrixStack[gMatrixListPos]);
    nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_NOPUSH | G_MTX_MUL | G_MTX_MODELVIEW);

    for (i = 0; i < 3; i++) {
        FI_OPEN("shape_spell_loop_263", i); /* FLKRX8b: the loop index is the sub-object key of the draws */
        s32 primA = i == 0 ? data->unk_34 : data->unk_34 * 100 / 255;
        for (j = 0; j < 3; j++) {
            FI_OPEN("shape_spell_loop_265", j); /* FLKRX8b: the loop index is the sub-object key of the draws */
            Vtx* v = vbuf + (i * 3 + j) * 4 * ncopy;
            nd_val_prim(0, 0, func_E00243BC(D_E0024CC0[j].unk_01, D_E0024CC0[j].unk_00), func_E00243BC(D_E0024CC0[j].unk_02, D_E0024CC0[j].unk_00), func_E00243BC(D_E0024CC0[j].unk_03, D_E0024CC0[j].unk_00), primA);
            nd_val_env(func_E0024324(D_E0024CC0[j].unk_01, D_E0024CC0[j].unk_00), func_E0024324(D_E0024CC0[j].unk_02, D_E0024CC0[j].unk_00), func_E0024324(D_E0024CC0[j].unk_03, D_E0024CC0[j].unk_00), 255);
            nd_val_tile_size(G_TX_RENDERTILE, 0, shape_spell_ult[j], 0x0100, shape_spell_ult[j] + 0x0100);
            nd_mesh_vtx(v, 4 * ncopy, 0);
            for (k = 0; k < ncopy; k++) {
                FI_OPEN("shape_spell_loop_271", k); /* FLKRX8b: the loop index is the sub-object key of the draws */
                nd_mesh_tri2(4 * k, 4 * k + 1, 4 * k + 2, 0, 4 * k, 4 * k + 2, 4 * k + 3, 0);
                FI_CLOSE();
            }
            FI_CLOSE();
        }
        FI_CLOSE();
    }

    nd_xf_pop(G_MTX_MODELVIEW);
}
