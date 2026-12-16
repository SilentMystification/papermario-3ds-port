# ws_QUIZMO2 (Haiku): Quizmo circle and X follow the wide 3D view
Worktree build3ds/wt/QUIZMO2 from main, branch QUIZMO2. PM_ROW=QUIZMO2 PM_LANE=QUIZMO2. Counters C1..C12: none.
## Cause (FACT, code read)
- quizmo_answer.c:36 draws the mark at fixed N64 screen place x 128..192, y 76..140 (10.2 units 512..768, 304..560), 1 texel per pixel.
  The 2D path puts it 1:1 at 40 + x (pm_gpu_rect.c:83 px()). It is centred (physical x 168..232).
- The 3D view is not 1:1 in wide. set_cam_viewport grows 12 20 296 200 to 0 0 320 240 (cam_main.c:482-484, pm_vp_wide_full).
  The projection keeps vfov with aspect 320 / 240 x 1.25 (cam_main.c:99). So the 3D content is 240 / 200 = 1.2 times its N64 size about
  the centre (physical 200, 120). An N64 point (x, y) of the 3D view lands at game 2D (160 + 1.2 (x - 160), 120 + 1.2 (y - 120)).
- So in wide the mark is 64 px where the 3D content it marks is 77 px, and its top is 8.8 px low. 4:3 mode does not grow the viewport.
- The D_09000400 list (assets/us/effects/gfx/D_09000400_3A2840.gfx.inc.c) sets only modes and a 32 x 32 I4 mirror tile. No vertex, no scissor.
- FADE2 link: Quizmo_HideWorld (Quizmo.inc.c:236-264) writes ShroudTintAmt directly. The ws_FADE2 cause does not apply here.
## Order (one commit, Edit tool, keep CRLF)
1. src/cam_main.c after pm_wide_draw_x (line 546-548) add:
```c
/* QUIZMO2: a fixed N64 screen place of the 3D view (10.2 or pixel units, centre c = 160 or 120 in the same units) in the grown wide
 * view (pm_wide_cam): the 3D content is 240 / 200 = 6 / 5 of its N64 size about the centre. Other views: v unchanged. */
s32 pm_wide_n64_pt(Camera* camera, s32 v, s32 c) {
    return pm_wide_cam(camera) ? c + (v - c) * 6 / 5 : v;
}
```
   Add `s32 pm_wide_n64_pt(Camera* camera, s32 v, s32 c);` after include/functions.h:197 (pm_wide_draw_x). Add `s32 pm_wide_cam(Camera* c);` there too if grep finds none.
2. src/effects/quizmo_answer.c:36. Before: `nd_rect_tex(512, 304, 768, 560, G_TX_RENDERTILE, 0, 1024, 1024, 1024);` After:
```c
    { Camera* cam = &gCameras[CAM_DEFAULT]; const s32 d = pm_wide_cam(cam) ? 853 : 1024; /* QUIZMO2: 1024 * 5 / 6 */
      nd_rect_tex(pm_wide_n64_pt(cam, 512, 640), pm_wide_n64_pt(cam, 304, 480), pm_wide_n64_pt(cam, 768, 640), pm_wide_n64_pt(cam, 560, 480),
                  G_TX_RENDERTILE, 0, 1024, d, d); }
```
3. Host test 3ds/tests/host.d/quizmo2.sh (frame as winbg3.sh: awk-extract pm_wide_n64_pt from cam_main.c, stub pm_wide_cam with a flag).
   Cases: wide 0: (512, 640) -> 512, (304, 480) -> 304. wide 1: 512 -> 487, 768 -> 793, 304 -> 269, 560 -> 576 (FACT: 640 + (-768 / 5) = 640 - 153 = 487
   with C division). Print `quizmo2 ok`. Seeded fault: sed `* 6 / 5` to `* 5 / 4`, must print FAIL.
## Gate (1 build, 1 Azahar run)
- Build, `sh 3ds/tools/nd_host_test.sh` PASS (quizmo2 ok), c0gate.
- `bench.py base spot_mac01_det --commit $(git merge-base HEAD main) --row QUIZMO2`, then `bench.py cmp spot_mac01_det --row QUIZMO2`: byte-equal.
## Fix rules
- A failing host case: fix the helper arithmetic only. A cmp DIFF: stop, hand back the output path.
- Do not move other 2D effects in this row.
Stop: gate passes, page deleted in the last commit. Hand back: commit hash, host line, cmp result. User check after merge (verify_list):
Chuck Quizmo with Widescreen on, answer right and wrong. The circle and the X sit on the stage as in 4:3.
