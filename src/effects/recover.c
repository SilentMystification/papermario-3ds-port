#include "common.h"
#include "pm_interp_fi.h" /* FLKRX8b */
#include "effects_internal.h"
#include "nd_gtab.h"
ND_PSO_DESC(pe_recover_223_k0, 0xfc127e24, 0xfffff3f9, 0x1e082cf0, 0x00551208, 0x00000000, 0x00000000, 0x00000000, 0x0000007f, 1, 0, 1, 0, 0, 0, 1, 0, 2, 0, 0, 0);
ND_PSO_DESC(pe_recover_223_k1, 0xfc123224, 0xff67ffff, 0x1e082cf0, 0x00504340, 0x00000000, 0x00000000, 0x00000000, 0x0000007f, 1, 0, 1, 0, 0, 0, 1, 0, 2, 0, 0, 0);
ND_PSO_DESC(pe_recover_223_k2, 0xfc127e24, 0xfffff3f9, 0x1e082cf0, 0x00551208, 0x00000000, 0x00000000, 0x00000000, 0x0000007f, 1, 0, 1, 0, 0, 0, 1, 0, 2, 0, 0, 0);
ND_PSO_DESC(pe_recover_223_k3, 0xfc123224, 0xff67ffff, 0x1e082cf0, 0x00504340, 0x00000000, 0x00000000, 0x00000000, 0x0000007f, 1, 0, 1, 0, 0, 0, 1, 0, 2, 0, 0, 0);
ND_PSO_DESC(pe_recover_240_k0, 0xfc127e24, 0xfffff3f9, 0x1e082cf0, 0x00551208, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 1, 0, 1, 0, 0, 0, 1, 0, 2, 0, 0, 0);
ND_PSO_DESC(pe_recover_240_k1, 0xfc123224, 0xff67ffff, 0x1e082cf0, 0x00504340, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 1, 0, 1, 0, 0, 0, 1, 0, 2, 0, 0, 0);
ND_PSO_DESC(pe_recover_240_k2, 0xfc127e24, 0xfffff3f9, 0x1e082cf0, 0x00551208, 0x00000000, 0x00000000, 0x00000000, 0x0000007f, 1, 0, 1, 0, 0, 0, 1, 0, 2, 0, 0, 0);
ND_PSO_DESC(pe_recover_240_k3, 0xfc123224, 0xff67ffff, 0x1e082cf0, 0x00504340, 0x00000000, 0x00000000, 0x00000000, 0x0000007f, 1, 0, 1, 0, 0, 0, 1, 0, 2, 0, 0, 0);
ND_PSO_DESC(pe_recover_226, 0xfc123224, 0xff67ffff, 0x1e082cf0, 0x00504340, 0x00200005, 0x00000000, 0x00000000, 0x0000007f, 1, 0, 1, 0, 0, 0, 1, 0, 2, 0, 0, 0);
ND_PSO_DESC(pe_recover_232, 0xfc123224, 0xff67ffff, 0x1e082cf0, 0x00504340, 0x00200005, 0x00000000, 0x00000000, 0x0000007f, 1, 0, 1, 0, 0, 0, 1, 0, 2, 0, 0, 0);
ND_PSO_DESC(pe_recover_234, 0xfc123224, 0xff67ffff, 0x1e082cf0, 0x00504340, 0x00200005, 0x00000000, 0x00000000, 0x0000007f, 1, 0, 1, 0, 0, 0, 1, 0, 2, 0, 0, 0);
#include "nd_val.h"
#include "nd_xf.h"
#include "nd_st.h"

NDN_DECL(D_09003200_385000);
NDN_DECL(D_09003298_385098);
NDN_DECL(D_09003330_385130);
NDN_DECL(D_090033D0_3851D0);
NDN_DECL(D_090033F0_3851F0);
NDN_DECL(D_09003410_385210);
NDN_DECL(D_09003430_385230);
NDN_DECL(D_09003450_385250);
NDN_DECL(D_09003470_385270);
NDN_DECL(D_09003490_385290);
NDN_DECL(D_090034B0_3852B0);
NDN_DECL(D_090034D0_3852D0);
NDN_DECL(D_09003540_385340);
NDN_DECL(D_09003580_385380);
NDN_DECL(D_090035C0_3853C0);
NDN_DECL(D_09003600_385400);
NDN_DECL(D_09003640_385440);
NDN_DECL(D_09003680_385480);
NDN_DECL(D_090036C0_3854C0);
NDN_DECL(D_09003700_385500);
NDN_DECL(D_09003740_385540);
NDN_DECL(D_09003780_385580);
NDN_DECL(D_090037C0_3855C0);
NDN_DECL(D_09003800_385600);

NdLst D_E0080AC0[] = { NDN(D_09003540_385340), NDN(D_09003580_385380), NDN(D_090035C0_3853C0),
                      NDN(D_09003600_385400), NDN(D_09003640_385440), NDN(D_09003680_385480),
                      NDN(D_090036C0_3854C0), NDN(D_09003700_385500), NDN(D_09003740_385540),
                      NDN(D_09003780_385580), NDN(D_090037C0_3855C0), NDN(D_09003800_385600) };

f32 D_E0080AF0[] = { 0.25f, 0.5f, 0.75f, 1.0f, 0.9f, 1.1f, 1.0f };

f32 D_E0080B0C[] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.2f, 0.9f, 1.0f };

void recover_init(EffectInstance* effect);
void recover_update(EffectInstance* effect);
void recover_render(EffectInstance* effect);
void func_E008042C(EffectInstance* effect);
void func_E0080448(EffectInstance* effect);

EffectInstance* recover_main(s32 type, f32 posX, f32 posY, f32 posZ, s32 duration) {
    EffectBlueprint bp;
    EffectInstance* effect;
    RecoverFXData* part;
    s32 numParts = 2;
    s32 i;

    bp.init = recover_init;
    bp.update = recover_update;
    bp.renderScene = recover_render;
    bp.renderUI = func_E008042C;
    bp.unk_00 = 0;
    bp.effectID = EFFECT_RECOVER;

    effect = create_effect_instance(&bp);
    effect->numParts = numParts;
    part = effect->data.recover = general_heap_malloc(numParts * sizeof(*part));
    ASSERT(effect->data.recover != nullptr);

    part->type = type;
    part->pos.x = posX;
    part->pos.y = posY;
    part->pos.z = posZ;
    part->timeLeft = 46;
    part->lifetime = 0;
    if (duration < 0) {
        part->unk_44 = 1;
        duration = -duration;
    } else {
        part->unk_44 = 0;
    }
    part->unk_40 = duration;

    part++;
    for (i = 1; i < numParts; i++, part++) {
        part->pos.x = 0.0f;
        part->pos.y = 0.0f;
        part->pos.z = 0.0f;
        part->offsetX = 0;
        part->vel.x = 0;
        part->vel.z = 0;
        part->unk_20 = 0;
        part->angle = 0;
        if (i == 1) {
            part->pos.x = 0.0f;
            part->unk_34 = 0;
            part->scaleX = 0.0f;
            part->scaleY = 0.0f;
            part->vel.y = 1.4f;
        } else {
            part->vel.y = 1.4f;
            part->unk_34 = i + 10;
            part->scaleX = 0.0f;
            part->scaleY = 0.0f;
            part->pos.x = ((i & 1) * 2 - 1) * ((i - 1) >> 1) * 4;
        }
        part->timeLeft = 0;
        part->alpha = 255;
    }

    return effect;
}

void recover_init(EffectInstance* effect) {
}

void recover_update(EffectInstance* effect) {
    RecoverFXData* part = effect->data.recover;
    s32 time;
    s32 i;

    part->timeLeft--;
    part->lifetime++;

    if (part->timeLeft < 0) {
        remove_effect(effect);
        return;
    }

    time = part->timeLeft;

    part++;
    for (i = 1; i < effect->numParts; i++, part++) {
        s32 unk_2C_2 = part->timeLeft;

        if (part->unk_34 <= 0 || --part->unk_34 <= 0) {
            if (unk_2C_2 >= 7) {
                part->scaleY = 1.0f;
                part->scaleX = 1.0f;
            } else {
                part->scaleX = D_E0080AF0[unk_2C_2];
                part->scaleY = D_E0080B0C[unk_2C_2];
            }

            part->pos.x += part->vel.x;
            part->pos.y += part->vel.y;
            part->pos.z += part->vel.z;
            part->angle = sin_deg(i * 38 + time * 12) * -30.0f;
            part->offsetX = cos_deg(i * 38 + time * 12) * 8.0f;

            if (time < 20) {
                part->offsetX *= (f32) time * 0.05;
                part->angle *= (f32) time * 0.05;
            }

            if (time < 10) {
                part->alpha = time * 25;
                part->vel.y *= 0.9;
            }

            part->timeLeft++;
        }
    }
}

void recover_render(EffectInstance* effect) {
}

void func_E008042C(EffectInstance* effect) {
    func_E0080448(effect);
}

void func_E0080448(EffectInstance* effect) {
    RecoverFXData* part = ((EffectInstance*)effect)->data.recover;
    s32 i;
    s32 type;
    s32 unk_40;
    s32 unk_44 = part->unk_44;
    Matrix4f sp18;
    Matrix4f sp58;
    Matrix4f sp98;

    nd_val_seg(0x09, VIRTUAL_TO_PHYSICAL(((EffectInstance*)effect)->shared->graphics));

    guTranslateF(sp18, part->pos.x, part->pos.y, part->pos.z);
    guRotateF(sp58, -gCameras[gCurrentCameraID].curYaw, 0.0f, 1.0f, 0.0f);
    guMtxCatF(sp58, sp18, sp98);
    guMtxF2L(sp98, &gDisplayContext->matrixStack[gMatrixListPos]);

    nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);

    type = part->type;
    unk_40 = part->unk_40;

    part++;
    for (i = 1; i < ((EffectInstance*)effect)->numParts; i++, part++) {
        FI_OPEN("recover_loop_204", i); /* FLKRX8b: the loop index is the sub-object key of the draws */
        if (part->unk_34 <= 0) {
            nd_val_prim(0, 0, 0, 0, 0, part->alpha);

            if (part->alpha == 255) {
                nd_pso_rm(AA_EN | CVG_DST_FULL | ZMODE_OPA | CVG_X_ALPHA | GBL_c1(G_BL_CLR_IN, G_BL_A_IN, G_BL_CLR_MEM, G_BL_A_MEM), AA_EN | CVG_DST_FULL | ZMODE_OPA | CVG_X_ALPHA | GBL_c2(G_BL_CLR_IN, G_BL_A_IN, G_BL_CLR_MEM, G_BL_A_MEM));
                nd_pso_cc(G_CC_MODULATEIDECALA, G_CC_MODULATEIDECALA);
            } else {
                nd_pso_rm(G_RM_CLD_SURF, G_RM_CLD_SURF2);
                nd_pso_cc(PM_CC_49, PM_CC_49);
            }

            nd_draw_list((type == 0 || type == 2) ? (unk_44 == 0 ? NDN(D_09003200_385000) : NDN(D_09003298_385098)) : NDN(D_09003330_385130), ND_SELF);

            guTranslateF(sp18, part->pos.x + part->offsetX, part->pos.y, part->pos.z);
            guScaleF(sp58, part->scaleX, part->scaleY, 1.0f);
            guMtxCatF(sp58, sp18, sp18);
            guMtxF2L(sp18, &gDisplayContext->matrixStack[gMatrixListPos]);

            nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);

            guRotateF(sp18, part->angle, 0.0f, 0.0f, 1.0f);
            guMtxF2L(sp18, &gDisplayContext->matrixStack[gMatrixListPos]);

            nd_xf_push(&gDisplayContext->matrixStack[gMatrixListPos++], G_MTX_PUSH | G_MTX_MUL | G_MTX_MODELVIEW);

            if (i == 1 && type != 2) {
                switch ((part->alpha != 255) + 2 * unk_44) {
                    case 0: nd_draw_list(NDN(D_090033D0_3851D0), pe_recover_223_k0); break;
                    case 1: nd_draw_list(NDN(D_090033D0_3851D0), pe_recover_223_k1); break;
                    case 2: nd_draw_list(NDN(D_090033D0_3851D0), pe_recover_223_k2); break;
                    default: nd_draw_list(NDN(D_090033D0_3851D0), pe_recover_223_k3); break;
                }
                nd_xf_pop(G_MTX_MODELVIEW);
                nd_draw_list(NDN(D_090034D0_3852D0), ND_SELF);

                if (unk_40 < 10 && unk_44 == 0) {
                    nd_draw_list(D_E0080AC0[unk_40], ND_SELF);
                    nd_draw_list(type == 0 ? NDN(D_09003410_385210) : NDN(D_09003470_385270), pe_recover_226);
                } else {
                    s32 ones = unk_40 % 10;
                    s32 tens = unk_44 == 0 ? (unk_40 / 10) : 10;

                    nd_draw_list(D_E0080AC0[ones], ND_SELF);
                    nd_draw_list(type == 0 ? NDN(D_09003450_385250) : NDN(D_090034B0_3852B0), pe_recover_232);
                    nd_draw_list(D_E0080AC0[tens], ND_SELF);
                    nd_draw_list(type == 0 ? NDN(D_09003430_385230) : NDN(D_09003490_385290), pe_recover_234);
                }
            } else {
                switch ((part->alpha != 255) + 2 * unk_44) {
                    case 0: nd_draw_list(NDN(D_090033F0_3851F0), pe_recover_240_k0); break;
                    case 1: nd_draw_list(NDN(D_090033F0_3851F0), pe_recover_240_k1); break;
                    case 2: nd_draw_list(NDN(D_090033F0_3851F0), pe_recover_240_k2); break;
                    default: nd_draw_list(NDN(D_090033F0_3851F0), pe_recover_240_k3); break;
                }
                nd_xf_pop(G_MTX_MODELVIEW);
            }

            nd_xf_pop(G_MTX_MODELVIEW);
        }
        FI_CLOSE();
    }

    nd_xf_pop(G_MTX_MODELVIEW);
}
