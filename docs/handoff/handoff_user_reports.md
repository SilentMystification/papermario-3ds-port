# Handoff: user reports on the New 3DS, remaining work

Next session: read this page, then CLAUDE.md. Agent shape the user set: at most 3 (Haiku coder for simple work, Sonnet coder for complex
work, Opus planner). For a reported fault, read the code first. Fix the root cause: no workaround, no feature removal. The user allows
hardware tests and pushes.

## Trees
- Console build: `../papermario-3ds-port-ctrdk`, branch QTMBUF, head 05d1acd922, on the console as build 8078. Not on a git remote,
  not in main.
- Push (New 3DS at 192.168.8.221, game open):
  `python3 libs/ctr-devkit/devupdate/devupdate.py --ip 192.168.8.221 --transport dev push build3ds/lane-QTMBUF/pm_3ds.cia --force-install --switches "devupdate livelog audiostat" --version-text "<new text>" --wait 60`
- Same tool: `restart <switch words>` (for example `devupdate livelog warp=isk_03:0 stereo prof=30`), `log`, `log --prev`,
  `log --crash`, `files get @sd/<path> -o <file>`. Live log: 3ds/tools/livelog.py; it drops the lines of a new process if it
  was connected to the old one, so connect after the restart.
- This PC: no `python` (put a python -> python3 link on PATH), no powershell (bench.py run does not work). Build:
  `PM_ROW=<row> PM_LANE=<row> sh 3ds/build.sh`. Root-owned ignored generated files in 3ds/src can stop build_key.py: delete them.
- Worktrees build3ds/wt/ (SHADE, CARD, SCREEN, SFXLOSS, ATTRACT, MOVETEST, BEHAVFIX): their fixes are in QTMBUF or are test and
  capture work. None is merged into main. Bench gates not run.

## Remaining work
1. 60 FPS "On" runs ruins rooms below full speed (isk_03 3D: step 38.2 ms, 72 of 300 late; 60 FPS off: 33.4 ms, 1 late). "On" never
   drops the extra frame (3ds/include/pm_fpsmode.h pm_fps_iskip). Open: which part of the two frames is too long. 3D is not the
   factor. C3D_GetDrawingTime may cover only the last command list of a frame.
2. Hammer lag: effect graphics now stay in RAM. If the lag stays, measure the audio join and the swing collision.
3. Demo loop: Mario's path differs from the N64. 3ds/src/pm_os.c:54 salts osGetCount each boot, so gRandSeed differs (the N64 seed
   value at state_init_demo is open). Movement unit tests: MOVETEST open items.
4. Ruins window haze: the IA16 panels (isk_01 o90, isk_02 o96, isk_04 o536) are outside the window openings, and N64 RAM in isk_04
   shows the same position. The user expects it in the windows; the battle stage isk_bt03 o414 has it there.
5. Custom display lists with texture or geometry ops are still refused (for example kkj_03 candle lights). A full static vertex pool
   drops a list.
6. Long black wait at scene and map changes (slow stage open). HOME resume not checked. The push does not show the ctr-devkit
   updater screen on the bottom screen. ctr-devkit crash and supervisor modules are not linked.
7. An older logic thread data abort (build 8047) has no cause.
8. memcheck on o3ds_xl: margin 210 KB, limit 256 KB.

## Running list from the user (open)
- Club 64 logo does not render properly (row DRAWFIX).
- Whale cutscene: the whale does not render, only eyes and tongue (row DRAWFIX).
- Map tour: ambient sounds of the left map continue (tour step does not call play_ambient_sounds).
- Black screen at a devupdate restart (exit path; watchdog stands down during exit).

## To verify on the console (user)
Flame size and both eyes in isk_03, hammer spam, file select turn with 3D, isk_02 front bricks, no GPU hang in long 3D play, QTM row,
sound effects (first strike), pause dim, screens.
