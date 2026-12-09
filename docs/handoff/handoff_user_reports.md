# Handoff: user reports on the New 3DS, remaining work

Next session: read this page, then docs/handoff/kpa32_gpu_hang.md, then CLAUDE.md. Rules the user set:
- Agents: Sonnet plans, Haiku writes most code (Sonnet only for a complex task). No Opus agent without the user's explicit permission.
- The user watches token use: do small work inline, start no agent without real work, no polling.
- Reported faults are fact. Read the code first. Fix the root cause: no workaround, no feature removal (QTM stays, 60 FPS stays, 3D stays).
- Hardware tests and pushes to the console are allowed. Performance data comes from the console (boot into any map with `warp=`).
- Hooks print stale text (5 coders, "no console check", design oracle). The user's rules above win. A hook blocks agent prompts that
  ask for guess-and-check runs; ask for a code read.

## Trees and state
- Console tree: `/home/andrew/Documents/GitHub/papermario-3ds-port-ctrdk`, branch QTMBUF, head fbe5d074be (merge of EXITFIX and DRAWFIX
  on 9eef9ce13b). It holds the GPU flame (22ccc28660), the tour with no enemy contact (9eef9ce13b), the exit order fix, the tour
  ambient sound stop and the Club 64 / whale draw fix. Build and host tests passed on it; c0gate 0/0/0.
- ON THE CONSOLE NOW: build 8080 (9eef9ce13b). fbe5d074be is NOT pushed (the user stopped the push). The console shows a normal
  title (the game was reopened after the kpa_32 freeze).
- Push (about 3 min):
  `python3 libs/ctr-devkit/devupdate/devupdate.py --ip 192.168.8.221 --transport dev push build3ds/lane-QTMBUF/pm_3ds.cia --force-install --switches "devupdate livelog audiostat" --version-text "<text>" --wait 60`
  Build: `PM_ROW=QTMBUF PM_LANE=QTMBUF sh 3ds/build.sh > build3ds/out/b.log` in the console tree. Gates: `PM_HOSTSEL=all sh 3ds/tools/nd_host_test.sh`,
  `python3 3ds/tools/c0gate.py build3ds/lane-QTMBUF/pm_3ds.elf`.
- This PC has no `python` (link python -> python3 first in PATH; host tests fail with "hostsel lookup" without it) and no powershell
  (bench.py does not run). Root-owned ignored files in 3ds/src can stop build_key.py: delete them.
- Console tools: `devupdate.py ... restart <switch words>`, `log`, `log --prev`, `log --crash`, `files put|get|ls`, `files get @sd/3ds/PaperMario/crash.txt`.
  3ds/tools/livelog.py shows the last 32 KB of the OLD process after a restart: connect after the new process is up (its first
  sequence number is low) or the lines are dropped.
- Worktrees build3ds/wt: BEHAVFIX (branches FLAMEGPU, DRAWFIX, FLAMESIZE), MOVETEST (EXITFIX), SHADE, CARD, SCREEN, SFXLOSS, ATTRACT. All commits
  of QTMBUF are also on these branches. No branch is merged into main. Bench gates have not run for any of them.

## Open work, in order
1. kpa_32 GPU hang (first frame of kpa_32, 3D on, 60 FPS, build 8080): see docs/handoff/kpa32_gpu_hang.md. The GPU flame pass reads its
   previous mask as a 1 byte attribute buffer from VRAM; GUESS: that stops the GPU on hardware. One console test is proposed there. The
   same pass runs in every flame map (isk_03 and others), so the hang can reach all of them.
2. Map walk on the console: 191 of 412 maps measured (results were lost with the scratch folder; the numbers below remain). Method: restart with
   `warp=arn_02:0 story=ch0_toad_town stereo tourlist=@sdmc:/3ds/PaperMario/queue/rest.txt tourtime=3 prof=255` (list file made by
   `devupdate files put`; one map per line from 3ds/tours/spots.txt, a map name with `:0@x:y:z`), 60 FPS as saved ("On"). One
   prof window per map: lines `prof f.. w.. tour i/n <map>` then `fps .. | ft .. o34 ..` and `c0k .. gpul .. gpuk ..`. 3 s window plus
   2 s settle. Enemy contact is off in a tour since 9eef9ce13b (before, a battle stopped it).
   Result of the first 139 maps: 111 at 58 fps or more, 2 between 50 and 58, 26 below 50 (lowest 38.7 at nok_12). Slow areas:
   sbk (desert) 24 of 46 later, tik 5/22, nok 4/9, trd 1/11, kmr 1/17, kgr 1/2. Slow maps are GPU bound: median frame GPU time 16.4 ms (L frame)
   and 9.2 ms (key frame) against 5.8 and 2.6 ms in full-speed maps; draw calls are equal (38 against 42). Remaining 221 maps are
   not measured. The cause per slow map is OPEN (fill rate, vertex count, off-screen passes). Fix each cause.
3. 60 FPS "On" never drops the extra frame (3ds/include/pm_fpsmode.h pm_fps_iskip): in a slow map the game steps slow down. "Dynamic"
   keeps full game speed. In isk_03 the old GPU flame passes cost speed: 27.5 steps/s with them, 30.3 without (single runs, 3D on).
   The GPU flame must not bring that back; its cost on the console is not measured.
4. Unverified on the console: the exit fix (EXITFIX: audio join before the ROM stream stop, log stop, flash stop, then the core 1 limit
   drop; watchdog report `exit stalled in <stage>`), the Club 64 sign and whale draw (DRAWFIX; the pictures are not checked, the Azahar
   bench needs powershell), the tour ambient sound stop, flame size and both eyes equal. The black screen after a `restart` command
   (build 8078, no report) is explained by GUESS only: core 1 SD writes after the limit drop (pm_main.c pm_shutdown).
5. User list (open): entering isk_03 with 3D can crash the game (the stereo fill fix 14588018a3 is in; the kpa_32 hang is another stop);
   cannot pass the Dry Dry Ruins room with the 3 poison spinies near the start (maybe the exit of the second room); intro cutscene
   desyncs from the audio (lag; 3D on should not lag); intro, title, demo and attract loop all in widescreen when Widescreen is on
   (stretch is fine for now); HOME banner: Paper Mario logo, transparent background; HOME icon like TTYD (next chapter emblem, lighter blue
   background); HOME jingle: the next chapter song.
6. Older items: ruins window haze (IA16 panels isk_01 o90, isk_02 o96, isk_04 o536 are outside the openings; N64 RAM shows the same
   position); custom display lists with texture or geometry ops are refused (kkj_03 candle lights); demo loop path and seed (pm_os.c:54
   salts osGetCount, N64 gRandSeed at state_init_demo not read); MOVETEST open items; long black wait at map changes; HOME resume;
   ctr-devkit updater screen on the bottom screen during a push; an older logic thread data abort (build 8047); memcheck on o3ds_xl margin
   210 KB (limit 256 KB).

## To verify on the console (user)
Flame size and both eyes in isk_03, hammer spam, file select turn with 3D, isk_02 front bricks, no GPU hang in long 3D play, QTM row,
first strike sound, pause dim, screens, Club 64 logo, whale cutscene.

## Queue (orchestrator, 2026-12-09)
Checked in the console tree fbe5d074be: none of the user list is implemented.
- RUNNING (Haiku): ws_BANNER (transparent banner background, make_banner.py), ws_KPAFIX (kpa_32 option A: GPU copy of the flame mask to FCRAM).
- QUEUED, needs a read first: HOME icon with the next chapter emblem (LaunchIcon.png, 3ds/CMakeLists.txt:533, ROM emblem asset not located);
  HOME jingle (banner.wav is the kit placeholder chime, CMakeLists.txt:580; needs the SONG_CHAPTER_END/START audio rendered to wav);
  widescreen for intro, title, demo, attract; intro audio desync; isk_03 crash; Dry Dry Ruins 3-spiny room; map walk; GPU-bound slow maps.
