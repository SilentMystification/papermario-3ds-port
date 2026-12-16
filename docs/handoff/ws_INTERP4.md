Model: Haiku (one scenario edit, the gate of INTERP2 runs again).
# INTERP4: pipe_curl_interp never reaches the pipe curl (scenario fault)
Start: branch INTERP2 tip 97e34e8e1c. New branch INTERP4 (fresh budget). PM_ROW=INTERP4 PM_LANE=INTERP4. Counters: none.
Cause (code read, FACT):
- The scenario is `warp=kmr_20:4 fps60 loglevel=info` (azt_scenarios.json pipe_curl_interp). It sets no story and no flag.
- kmr_20/main.c:41-48: at entry 4, with GF_KMR20_ReunitedWithLuigi false and GB_StoryProgress below STORY_CH3_INVITED_TO_BOOS_MANSION,
  the script sets MF_LuigiWaiting true.
- kmr_20/main.c:85-95: then the player goes to NPC_DISPOSE_LOCATION and EVS_Pipe_EnterVertical waits for MF_ReadyForPlayerEntry.
- kmr_20/npc.c:111 SpeakToPlayer MSG_CH0_00DB waits for a button press. The scenario has no padscript. npc.c:124 (the flag) never runs.
- So IMGFX_ANIM_VERTICAL_PIPE_CURL (Pipe.inc.c:132) never starts, and the ivtx line cannot print. The INTERP2 code is not shown wrong.
- With GB_StoryProgress at or above STORY_CH3_INVITED_TO_BOOS_MANSION (-50, include/enums.h:88), main.c:97-99 runs EVS_Pipe_EnterVertical at once.
  The only story= preset above -50 is `epilogue` (3ds/src/pm_warp.c:59, STORY_EPILOGUE). main.c:37-39 sets the epilogue only for entry 2.
Edit (the only one):
- 3ds/tools/azt_scenarios.json, scenario pipe_curl_interp, key "debug":
  before: `"debug": "warp=kmr_20:4 fps60 loglevel=info",`
  after:  `"debug": "warp=kmr_20:4 story=epilogue fps60 loglevel=info",`
- Same scenario, key "subject": add the words "story=epilogue skips the Luigi scene (kmr_20/main.c:41-48)".
Proof:
- Host test: the existing 3ds/tests/host.d/interp2.sh (pm_interp_vtx / pm_interp_vfind, its seeded fault). No new host test: no code changes.
- Gate (exact, 1 build, 2 Azahar runs at most):
  1. `bench.py run pipe_curl_interp --row INTERP4 --why "pipe curl ivtx line, story=epilogue"`: the run ends on `ivtx f<n> slots <k> subst <m>`
     with k and m above 0.
  2. `bench.py cmp spot_mac01_det --row INTERP4 --commit $(git merge-base HEAD main)`: byte-equal.
May edit: only the scenario entry above. A JSON syntax fault is mechanical: fix it.
Stop: when the run ends without the ivtx line, do not change code. Hand back the run log path. The oracle reads it (no second diagnosis run).
Hand back: SubagentHandback with the commit hash, the ivtx line, the cmp line. First line names the row and the result.
