# ws_KAMEKFX: wrong transparent box over Kamek's purple lightning in the intro (Haiku)
Worktree build3ds/wt/KAMEKFX, branch KAMEKFX (from QTMBUF). Read CLAUDE.md rules 1 to 7.
## Fact (user report, hardware)
In the intro cutscene (hos_05, Bowser in the Star Sanctum, src/world/area_hos/hos_05/intro.c), when Kamek uses the purple lightning attack, a transparent box is drawn over the effect. It does not belong there.
## Task (code read first, no guess and check)
1. Find the effect Kamek's purple lightning uses (grep intro.c for PlayEffect and EFFECT_ names near the Kamek attack script; also the hos_05 model_fx.c custom gfx: setup_gfx_light_beam and setup_gfx_starship_shimmer set a combiner with nd_pso_cc and a prim alpha with nd_val_prim). Name the effect, its draw function (src/effects/*.c, appendGfx) and the render mode and combiner it sets.
2. Read how the port draws that effect (3ds/src/nd_*.c, pm_gpu.c, pm_gpu_rect.c: render mode, blend, depth, alpha test, texture rects and fills with alpha, scissor and viewport). Find why a box (a quad or rect whose alpha or blend is wrong, a fill with alpha, a texture whose alpha channel is lost, or a depth/z write that covers the effect) appears. Compare with what the N64 render mode word says for that draw. Name the cause with file:line (FACT/GUESS).
3. Fix the cause. Add a host test in nd_host if the logic is pure. Build, `PM_HOSTSEL=all sh 3ds/tools/nd_host_test.sh`, c0gate. No console. At most 1 Azahar start via 3ds/run_azahar.sh, only as the gate of a finished fix; no picture looking (CLAUDE.md rule 2): the byte compare is bench.py, which needs powershell: say so, do not claim one.
4. Commit changed files only. Hand back: effect name, cause (file:line), fix, gate values.
