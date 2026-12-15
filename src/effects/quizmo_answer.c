#include "common.h"
#include "effects_internal.h"
#include "nd_gtab.h"
#include "nd_val.h"
#include "nd_st.h"
#include "nd_tx.h"

NDN_DECL(D_09000400_3A2840);
NDN_DECL(D_090004A8_3A28E8);

EffectInstance* quizmo_answer_main(s32 arg0, f32 arg1, f32 arg2, f32 arg3) {
    EffectBlueprint bp;
    EffectInstance* effect;

    bp.unk_00 = 0;
    bp.init = nullptr;
    bp.update = nullptr;
    bp.renderScene = nullptr;
    bp.renderUI = nullptr;
    bp.effectID = EFFECT_QUIZMO_ANSWER;

    effect = create_effect_instance(&bp);
    effect->data.quizmoAnswer = nullptr;

    nd_val_seg(0x09, VIRTUAL_TO_PHYSICAL(effect->shared->graphics));

    if (arg0 == 0) {
        nd_draw_list(NDN(D_09000400_3A2840), ND_SELF);
        nd_val_prim(0, 0, 255, 64, 64, 230);
    } else {
        nd_draw_list(NDN(D_090004A8_3A28E8), ND_SELF);
        nd_val_prim(0, 0, 80, 80, 255, 230);
    }

    nd_pso_scis(G_SC_NON_INTERLACE, 0, 0, 320, 240);
    { Camera* cam = &gCameras[CAM_DEFAULT]; const s32 d = pm_wide_cam(cam) ? 853 : 1024; /* QUIZMO2: 1024 * 5 / 6 */
      nd_rect_tex(pm_wide_n64_pt(cam, 512, 640), pm_wide_n64_pt(cam, 304, 480), pm_wide_n64_pt(cam, 768, 640), pm_wide_n64_pt(cam, 560, 480),
                  G_TX_RENDERTILE, 0, 1024, d, d); }
    nd_val_seg(0x00, nullptr);

    remove_effect(effect);
    return nullptr;
}
