Model: Haiku (one scenario line edit and one Azahar run on branch SEED2; no game code edit; no console).
# SEED3: reach page 4 of MSG_MAC_Plaza_0066 so the msgspr line prints
## Facts (code read and the runs)
- Story and pos are right now. Run SEED4: story -102 (log #138), `debug talk anchor: speaker 18` (NPC_MinhT = 18, mac_01.h:60), and
  `actionState 12` (TALK). -102 gives MSG_MAC_Plaza_0066 (flower_gate.inc.c:469-470, :523-526, :544).
- The msgspr line prints only in the MSG_PRINT_FUNC_ANIM_SPRITE case of the draw loop (SEED2 msg_draw.c:1008-1027, helper :158-171).
  The ANIM_SPRITE codes are on page 4 (03_ToadTownPlaza.msg:1072-1076). The draw reaches them only when page 4 is in the print buffer.
- Why page 4 was never reached (cause b). msg.c:1317-1318 print 1 char per frame. An A press while a page still prints only sets
  PRINT_QUICKLY (msg.c:410-414). Only an A press in the WAITING state goes to the next page (msg.c:286-291).
  The padscript unit is a scan, and 2 scans are 1 game frame (pm_input.c:43). So wait150 is 75 frames between presses. Page 3 has about
  90 characters and a pause (msg:1067-1071), so it prints for more than 75 frames (GUESS: the exact count with the window fade is OPEN).
  Presses 2 to 5 therefore split between page ends and print skips. The talk stopped before page 4 with no press left (GUESS: it follows from the print time above; no msgspr line is FACT).
  The padscript was done at f459, and the run kept the talk open to f600 (log #274, #289).
- A held B also advances. In WAITING, `curButtons & BUTTON_B` goes to the next page (msg.c:286). In PRINTING it prints quickly (msg.c:410).
  So a held B runs every page to its end and then goes on. The draw runs every frame, so page 4 is drawn on at least 1 frame, and the
  first msgspr line ends the run (the until line).
## Edit (branch SEED2, one commit)
- azt_scenarios.json, seed_minht "debug":
  before: `warp=mac_01:0 story=ch1_start pos=150:20:455 padscript=wait60,A,wait150,A,wait150,A,wait150,A,wait150,A,wait150 msgspr loglevel=debug`
  after:  `warp=mac_01:0 story=ch1_start pos=150:20:455 padscript=wait60,A,wait60,B*900 msgspr loglevel=debug`
  (A starts the talk. 30 frames later B is held for 450 frames.)
- Keep cap 45 (it counts from the game start now) and the until line `msgspr f\d+`.
## Run (one start in Azahar, row SEED4)
- `python 3ds/tools/bench.py run seed_minht --row SEED4 --why "SEED3: held B runs MSG_MAC_Plaza_0066 to the picture page"`
## Decision (hand back the first 4 msgspr lines and the result)
- `ok 0`: NpcSpriteData[0x99] is NULL at the talk (sprite.c:1401-1416). Cause (a) is proven. The oracle writes the fix page from the sprite load and free path.
- `ok 1 w 48 h 56` with img and pal not 0: the raster is found. The fault is in the draw. The oracle writes the fix page from msg_draw.c:990-1010.
- No msgspr line: hand back the last 3 `poswarp state` lines and the `padscript: done` line. Do not run again.
