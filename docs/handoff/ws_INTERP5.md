Model: Haiku (one scenario word, then the gate).
# INTERP5: pipe_curl_interp has no t = 0.5 walk in Azahar (frame skip), add det
Start: branch INTERP4 tip (scenario e499eac8aa). New branch INTERP5 (fresh budget). PM_ROW=INTERP5 PM_LANE=INTERP5. Counters: none.
Answers (code read, FACT):
- Scenario form: `warp=<map>:<entry> story=<name>` is the form of working scenarios (azt_scenarios.json: `warp=mac_01:0 story=ch0_toad_town`).
  pm_warp.c:55-59 knows `epilogue`. pm_warp.c:839 logs `warp: %s entry %d ...` at info level. INTERP4_run1.txt holds only the tail
  of the log (#231-#236), so the missing warp line there is no evidence.
- kmr_20 entry 4 is the arrival through the pipe: kmr_20/main.c:97-99 runs EVS_Pipe_EnterVertical when MF_LuigiWaiting is false.
  Pipe.inc.c:115-132 puts the player 40 below the pipe and plays IMGFX_ANIM_VERTICAL_PIPE_CURL reversed. With story=epilogue
  (above -50, include/enums.h:88) main.c:41-48 leaves MF_LuigiWaiting false. So the curl starts at once. No pos= or button is needed.
- The cause of no ivtx line: the scenario has no `det`. pm_main.c:793: without det, with the fps60 switch and pm_opt.fps60 not
  PM_FPS_ON, pm_fps_iskip (Dynamic) sets LGF_ISKIP when a step is late. pm_nusys.c:171 then skips pm_interp_lerp, so vtx_lerp
  (INTERP4 pm_interp.c:172-186) never runs and never logs. Azahar steps are late. spot_mac01_fps60_det uses `fps60 ... det` for this reason.
Edit (the only one):
- 3ds/tools/azt_scenarios.json, scenario pipe_curl_interp, key "debug":
  before: `"debug": "warp=kmr_20:4 story=epilogue fps60 loglevel=info",`
  after:  `"debug": "warp=kmr_20:4 story=epilogue fps60 det loglevel=info",`
Proof:
- Host test: 3ds/tests/host.d/interp2.sh (the lerp and the slot find, with its seeded fault). It is the main proof of the code.
- Gate (exact, 1 build, 2 Azahar runs):
  1. `bench.py cmp spot_mac01_fps60_det --row INTERP5 --commit $(git merge-base HEAD main)`: byte-equal. This gate does not need the pipe:
     it proves that the t = 0.5 walk of a scene with no vertex slot is unchanged.
  2. `bench.py run pipe_curl_interp --row INTERP5 --why "ivtx with det"`: ends on `ivtx f<n> slots <k> subst <m>`, k and m above 0.
     It only shows that the line prints. If it fails again, do not change code: hand back the full log path (build3ds/out/INTERP5_pipe_log.txt,
     a copy of last_log.txt). Gate 1 and the host test still decide the merge.
May edit: only the scenario entry above. A JSON fault is mechanical: fix it.
Stop: commit. Hand back: SubagentHandback, first line `INTERP5 <pass|fail> <commit>`, then the host line, the cmp line, the ivtx line or the log path.
