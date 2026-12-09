# ws_WIDE: widescreen for intro, title, demo and attract loop (Haiku)
Worktree build3ds/wt/WIDE, branch WIDE. Read CLAUDE.md, then docs/handoff/plan_widewin.md sections 1 only (the clip path and the modes: Native, Widescreen pm_wide, Fullscreen pm_stretch).
## Fact (user report)
With Widescreen on, the intro cutscene, title screen, demo and attract loop still show 4:3. The user accepts that some parts are stretched.
## Task (code read first, no guess and check)
1. Find, by reading, where pm_wide / pm_stretch (pm_gpu.c:1880-1881, pm_options.c:307-310) is forced off or ignored in the game states intro, title, demo and attract loop (grep pm_wide, pm_stretch, pm_wout, state names in 3ds/src and src/state_*.c). Write the cause with file:line in your hand-back.
2. Fix each path so these states use the same output path as the other game states, with stretch where the content is a full-screen image (title logo, copyright, press start, intro images). Reuse the existing Fullscreen path (pm_stretch behaviour: pm_wout) for full-screen 2D images; do not add a new mode.
3. Add a host unit test in nd_host if the logic is pure (a decision function of state + mode).
4. Build, `PM_HOSTSEL=all sh 3ds/tools/nd_host_test.sh`, c0gate (`python3 3ds/tools/c0gate.py build3ds/lane-WIDE/pm_3ds.elf`); read the last 20 lines of each. Commit changed files. No console, no emulator unless the code read leaves a fact open (max 2 runs, state the until-line).
If a state needs a large redesign, hand back the trace instead of a half fix.
