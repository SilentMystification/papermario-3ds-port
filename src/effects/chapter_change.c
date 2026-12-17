#include "common.h"
#include "effects_internal.h"
#include "message_ids.h"
#include "nd_gtab.h"
#include "nd_val.h"
#include "nd_tx.h"
#include "nd_at.h"

extern int pm_wide; /* CHAPW1: game_modes.c pm_aspect_for_mode; the chapter card follows the wide view */

typedef struct {
    /* 0x00 */ NdLst displayList;
    /* 0x04 */ s16 x;
    /* 0x06 */ s16 y;
    /* 0x08 */ s16 width;
    /* 0x0A */ s16 height;
} UnkStruct; // size: 0xC

NDN_DECL(D_0900BE40_3F7CA0);
NDN_DECL(D_0900BE88_3F7CE8);
NDN_DECL(D_0900BED0_3F7D30);
NDN_DECL(D_0900BF18_3F7D78);
NDN_DECL(D_0900BF60_3F7DC0);
NDN_DECL(D_0900BFA8_3F7E08);
NDN_DECL(D_0900BFF0_3F7E50);
NDN_DECL(D_0900C038_3F7E98);
NDN_DECL(D_0900C080_3F7EE0);
NDN_DECL(D_0900C168_3F7FC8);
NDN_DECL(D_0900C1B0_3F8010);
NDN_DECL(D_0900C1F8_3F8058);
NDN_DECL(D_0900C240_3F80A0);
NDN_DECL(D_0900C328_3F8188);
NDN_DECL(D_0900C370_3F81D0);
NDN_DECL(D_0900C458_3F82B8);
NDN_DECL(D_0900C540_3F83A0);

s32 D_E010E750[] = {
    -1,
    MSG_Menus_019D, MSG_Menus_019E, MSG_Menus_019F,
    MSG_Menus_01A0, MSG_Menus_01A1, MSG_Menus_01A2,
    MSG_Menus_01A3, MSG_Menus_01A4, MSG_Menus_019C,
    -1, -1, -1, -1, -1, -1, -1, -1, -1
};

UnkStruct D_E010E79C[] = {
    { NDN(D_0900C080_3F7EE0), 104,  0, 128, 10 },
    { NDN(D_0900C168_3F7FC8), 104, 10, 128, 10 },
    { NDN(D_0900C1B0_3F8010), 104, 20, 128, 10 },
    { NDN(D_0900C1F8_3F8058), 104, 30, 128, 10 },
    {              nullptr,   0,  0,   0,  0 }
};

UnkStruct D_E010E7D8[] = {
    { NDN(D_0900C458_3F82B8), -16, -6, 144, 20 },
    { NDN(D_0900C540_3F83A0), -16, 14, 144, 20 },
    {              nullptr,   0,  0,   0,  0 }
};

UnkStruct D_E010E7FC[] = {
    { NDN(D_0900C080_3F7EE0), 0, -6, 128, 10 },
    { NDN(D_0900C168_3F7FC8), 0,  4, 128, 10 },
    { NDN(D_0900C1B0_3F8010), 0, 14, 128, 10 },
    { NDN(D_0900C1F8_3F8058), 0, 24, 128, 10 },
    {              nullptr, 0,  0,   0,  0 }
};

UnkStruct D_E010E838[] = {
    { NDN(D_0900C240_3F80A0),   0,  0, 104, 20 },
    { NDN(D_0900C328_3F8188),   0, 20, 104, 20 },
    { NDN(D_0900C370_3F81D0), 232,  0,  16, 40 },
    {              nullptr,   0,  0,   0,  0 }
};


#define X_VAR 128
#define Y_VAR -33

UnkStruct D_E010E868[] = {
    { NDN(D_0900BE40_3F7CA0), X_VAR, Y_VAR, 64, 64 },
    {              nullptr,     0,     0,  0,  0 },
    { NDN(D_0900BE88_3F7CE8), X_VAR, Y_VAR, 64, 64 },
    {              nullptr,     0,     0,  0,  0 },
    { NDN(D_0900BED0_3F7D30), X_VAR, Y_VAR, 64, 64 },
    {              nullptr,     0,     0,  0,  0 },
    { NDN(D_0900BF18_3F7D78), X_VAR, Y_VAR, 64, 64 },
    {              nullptr,     0,     0,  0,  0 },
    { NDN(D_0900BF60_3F7DC0), X_VAR, Y_VAR, 64, 64 },
    {              nullptr,     0,     0,  0,  0 },
    { NDN(D_0900BFA8_3F7E08), X_VAR, Y_VAR, 64, 64 },
    {              nullptr,     0,     0,  0,  0 },
    { NDN(D_0900BFF0_3F7E50), X_VAR, Y_VAR, 64, 64 },
    {              nullptr,     0,     0,  0,  0 },
    { NDN(D_0900C038_3F7E98), X_VAR, Y_VAR, 64, 64 },
    {              nullptr,     0,     0,  0,  0 }
};

void chapter_change_init(EffectInstance* effect);
void chapter_change_update(EffectInstance* effect);
void chapter_change_render(EffectInstance* effect);
void chapter_change_appendGfx(void* effect);

void func_E010E000(ChapterChangeFXData* data, s32 arg1, UnkStruct* arg2) {
    s32 unk_1C = data->lifetime;
    UnkStruct* it;
    f32 posX;
    f32 posY;
    s32 temp;

    if (arg1 == 0) {
        posX = data->chapterPos.x;
        posY = data->chapterPos.y;
    } else {
        posX = data->endOfPos.x;
        posY = data->endOfPos.y;
    }

    if (arg2 != nullptr) {
        for (it = arg2; it->displayList != nullptr; it++) {
            nd_draw_list(it->displayList, ND_SELF);

            temp = it->x - 384;
            nd_val_tile_size(1, (unk_1C * 4 - temp) * 4, 0, (unk_1C * 4 - it->x + 511) * 4, 0);
            /* CHAPW1: the title rect is a 2D texture rect, so it maps 1:1 + 40 unless the scene bracket is open. Wide: the bracket maps it 1.25 x like the 3D
             * stage display list above (same frame as the stage); 4:3 keeps 40 + x. */
            if (pm_wide) nd_mark(G_PM_ND_SCENE2D, 1);
            nd_rect_scis((posX + it->x) * 4, (posY + it->y) * 4, (posX + it->x + it->width) * 4, (posY + it->y + it->height) * 4, G_TX_RENDERTILE, 0, 0, 1024, 1024);
            if (pm_wide) nd_mark(G_PM_ND_SCENE2D, 0);
        }

    }
}

EffectInstance* chapter_change_main(s32 arg0, f32 posX, f32 posY, f32 arg3, f32 arg4, s32 duration) {
    EffectBlueprint bp;
    ChapterChangeFXData* data;
    EffectInstance* effect;
    s32 numParts = 1;

    bp.init = chapter_change_init;
    bp.update = chapter_change_update;
    bp.renderScene = chapter_change_render;
    bp.unk_00 = 0;
    bp.renderUI = nullptr;
    bp.effectID = EFFECT_CHAPTER_CHANGE;

    effect = create_effect_instance(&bp);
    effect->numParts = numParts;
    data = effect->data.chapterChange = general_heap_malloc(numParts * sizeof(*data));
    ASSERT(effect->data.chapterChange != nullptr);

    data->unk_00 = arg0;
    data->lifetime = 0;
    if (duration <= 0) {
        data->timeLeft = 1000;
    } else {
        data->timeLeft = duration;
    }
    data->chapterPos.x = data->endOfPos.x = posX;
    data->chapterPos.y = data->endOfPos.y = posY;
    data->unk_0C = arg3;
    data->unk_50 = arg4;
    data->unk_20 = 255;
    data->unk_24 = 255;
    data->unk_28 = 255;
    data->unk_2C = 255;
    data->unk_30 = 0;
    data->unk_34 = 0;
    data->unk_38 = 0;
    if (arg0 == 0 || (arg0 >= 10 && arg0 <= 18)) {
        data->unk_3C = 0;
    } else {
        data->unk_3C = 255;
    }
    data->unk_54 = D_E010E750[arg0];
    if (data->unk_54 >= 0) {
        data->unk_40 = 160;
        data->unk_44 = 160;
        data->unk_48 = get_msg_width(data->unk_54, 0);
        data->unk_4C = 24;
    }

    return effect;
}

void chapter_change_init(EffectInstance* effect) {
}

void chapter_change_update(EffectInstance* effect) {
    ChapterChangeFXData* data = effect->data.chapterChange;

    if (effect->flags & FX_INSTANCE_FLAG_DISMISS) {
        effect->flags &= ~FX_INSTANCE_FLAG_DISMISS;
        data->timeLeft = 16;
    }

    if (data->timeLeft < 1000) {
        data->timeLeft--;
    }

    data->lifetime++;

    if (data->timeLeft < 0) {
        remove_effect(effect);
    }
}

void chapter_change_render(EffectInstance* effect) {
    RenderTask renderTask;
    RenderTask* retTask;

    renderTask.appendGfx = chapter_change_appendGfx;
    renderTask.appendGfxArg = effect;
    renderTask.dist = 10;
    renderTask.renderMode = RENDER_MODE_CLOUD_NO_ZCMP;

    retTask = queue_render_task(&renderTask);
    retTask->renderMode |= RENDER_TASK_FLAG_REFLECT_FLOOR;
}

void chapter_change_appendGfx(void* effect) {
    ChapterChangeFXData* data = ((EffectInstance*)effect)->data.chapterChange;
    s32 unk_2C = data->unk_2C;
    u32 unk_00 = data->unk_00;
    UnkStruct* ptr0;
    UnkStruct* ptr1;

    nd_val_seg(0x09, VIRTUAL_TO_PHYSICAL(((EffectInstance*)effect)->shared->graphics));

    switch (unk_00) {
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
            ptr0 = D_E010E7FC;
            ptr1 = &D_E010E868[(unk_00 - 1) * 2];
            break;
        case 9:
            ptr0 = D_E010E7D8;
            ptr1 = nullptr;
            break;
        case 0:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
        case 16:
        case 17:
        case 18:
            ptr0 = D_E010E79C;
            ptr1 = D_E010E838;
            break;
        default:
            ptr1 = nullptr;
            ptr0 = nullptr;
            break;
    }

    nd_val_prim(0, 0, data->unk_20, data->unk_24, data->unk_28, unk_2C);
    nd_val_env(data->unk_30, data->unk_34, data->unk_38, data->unk_3C);

    func_E010E000(data, 0, ptr0);
    func_E010E000(data, 1, ptr1);

    if (data->unk_54 >= 0) {
        draw_msg(data->unk_54, data->unk_40 - data->unk_48, data->unk_44, 255, 21, 0);
    }

}
