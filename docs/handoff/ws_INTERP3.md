Model: Sonnet. Reason: the fix adds an anchor flag that crosses the game op stream, the core 1 record (nd_rec.c) and the core 0 rect run (nd_walk.c). The exact lines of the rect run are not fixed in this page.
# INTERP3: HUD rects at 60 fps with byte-equal key frames
Start: main. New branch INTERP3. Do not merge branch INTERP (5dc3b091cf). Its gate failed (spot_mac01_fps60_det 0/12, build3ds/wt/INTERP/build3ds/out/cmp_spot_interp.txt).
Cause of the failed gate (code read):
- FACT hud_element.c:2688-2703: pm_anchor_begin loads an ortho projection, a modelview translate, the viewport sAnchorViewport, geometry mode 0 and tex on.
- FACT hud_element.c:2705-2712: pm_anchor_end pops only the modelview. Projection, viewport, geometry and tex stay for main_loop.c:222-230.
- FACT hud_element.c:2714-2745: pm_anchor_rect replaces the texture rect with a 2-triangle mesh. The key frame (t = 1) then draws a mesh, not a rect.
  So the key frame cannot be byte-equal to main with this method.
Design (key frame unchanged by construction):
1. pm_anchor_begin keeps FI_OPEN and the modelview push of guTranslate(x, y) (hud_element.c:2692, :2695-2696). Delete the guOrtho push, nd_xf_viewport,
   nd_pso_geom_load(0) and nd_tex_on (:2693-2694, :2697-2699). pm_anchor_end stays.
2. pm_anchor_rect returns false. The caller then draws the normal rect (hud_element.c:502-507, msg.c:2260).
3. Mark each texture rect drawn while sAnchorOpen. Use the free record word p[1] of nd_rec_texrect (nd_rec.c:541, now 0): p[1] = 1 for an anchored rect.
   The game side sets the mark through one new nd op before and after the anchored rects. Grep every writer and reader of the texrect record first
   (NDC_TEXRECT, nd_rtex_run nd_walk.c:258, nd_rec.c:761 and :937) and list them in the commit.
4. In the rect run (nd_rtex_run), for a marked rect and only when pm_interp_repl is 1: shift the screen x and y by the translate difference of the
   L and K modelview (nd_mv[nd_mv_sp][3][0..1] minus nd_mv_k[nd_mv_sp][3][0..1], nd_mtx.c:10-16), rounded to quarter pixels.
   When pm_interp_repl is 0 the shift is 0, and the rect words are the same as on main.
5. Put the shift in one pure function in nd_mtx.c (host-buildable, nd_mtx.c:1-3): int nd_anchor_dxy(int repl, int* dx4, int* dy4).
Host test (3ds/tests/host.d/anchor.sh, builds nd_mtx.c alone):
- repl 0, L and K differ: dx4 = dy4 = 0.
- repl 1, L translate (10.5, 20), K translate (10, 20): dx4 = 2, dy4 = 0.
- repl 1, L = K: 0, 0.
- Seeded fault: -DANCHOR_FAULT makes the function return the L translate (not the difference). The case "repl 0" must then fail.
Gate (exact, 1 build, 2 Azahar runs at most):
- sh 3ds/tools/nd_host_test.sh passes. c0gate as every commit.
- bench.py cmp spot_mac01_fps60_det --row INTERP3 --commit $(git merge-base HEAD main): 12/12 byte-equal (the HUD does not move in this scene, so L and K shifts are 0).
- bench.py cmp hudfb_drec --row INTERP3 --commit $(git merge-base HEAD main): byte-equal.
May edit: hud_element.c (anchor functions only), msg.c:2260 block, nd_rec.c texrect record, nd_walk.c nd_rtex_run, nd_mtx.c, nd.h (prototype), the new test.
Stop: gate passes, commit. A failed gate: hand back with the cmp output path. No diagnosis run.
Hand back: SubagentHandback with the commit hash, the host test line, the two cmp lines. Counter: none moves (60 fps HUD motion, user check).
