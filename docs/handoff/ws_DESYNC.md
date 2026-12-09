# ws_DESYNC: intro cutscene picture desyncs from the audio (Sonnet)
Worktree build3ds/wt/DESYNC, branch DESYNC. Read CLAUDE.md rules 1 to 7 first.
## Fact (user report)
With 3D on, the intro cutscene picture runs behind the audio. The user guesses lag. 3D on should not lag.
## Task (code read first: producer, state, draw call; CLAUDE.md rule 1)
1. Read how the intro advances: the game state (src/state_*.c intro/logos/title), its timers (frame counters vs wall clock), how the port steps game logic with 3D on (3ds/include/pm_fpsmode.h pm_fps_iskip, the step rate in 3D, the 60 FPS mode), and how the intro audio (BGM/SFX sequence) is clocked. Name the cause of the drift with file:line: which clock the audio follows and which the picture follows, and why 3D makes the picture slower (GPU bound frames? a step dropped? the stereo second eye cost?).
2. Fix the root cause: no workaround, no feature retreat (3D, 60 FPS stay). If the cause is the cost of the intro frames in 3D, find the draw or pass that costs it (3ds/src/pm_gpu.c, prof counters) and fix that; if it is the step clock, make the picture follow the same clock as the audio.
3. Add a host test if the logic is pure. Build, host tests, c0gate as in the other pages (`PM_ROW=DESYNC PM_LANE=DESYNC sh 3ds/build.sh`). Console data only through the orchestrator: if you need a console measurement, hand back the exact switches and the lines you want.
4. Commit changed files. Hand back with the cause (file:line), the fix, the gate values.
