Model: Haiku (one scenario line edit and one diagnosis run on branch SEED2; no game code edit).
# SEED3: run seed_minht with the story that gives the seed message
## Why run 3 showed no picture (FACT, code read and the run output)
- The talk did start with Minh T. The output has `debug talk anchor: speaker 18`, and NPC_MinhT = 18 (mac_01.h:60).
  From f300 to f1500 the output has `inputDisabled 1 actionState 12` (12 = TALK). So the pos 150:20:455 is right.
- The message was wrong. story=ch0_toad_town is STORY_CH0_ARRIVED_AT_TOAD_TOWN = -107 (pm_warp.c:55, enums.h:31).
  EVS_NpcInteract_MinhT (flower_gate.inc.c:466-468) gives MSG_MAC_Plaza_0065 for story < STORY_CH0_MET_STAR_SPIRITS (-106).
  MSG_MAC_Plaza_0066 needs LVar2 = 1 (:469-470: story from -106 to below STORY_CH3_STAR_SPIRIT_RESCUED -15) and no planted seed (:523-526).
- The picture is on page 4 of 0066 (03_ToadTownPlaza.msg:1057-1072: 3 pages end with [Wait][Next] before the AnimSprite codes).
  So the talk needs 1 A to start, then 3 A to reach page 4. Run 3 pressed A once (padscript=wait60,A,wait90).
- story=ch1_start is STORY_CH1_SPOKE_WITH_MERLIN = -102 (pm_warp.c:56, enums.h:36): inside the 0066 range.
  Bubulb (NPC 0x99 sprite) is in NpcData_Townsfolk (npc.c:2240-2249). Its init (flower_gate.inc.c:175-188) does not remove it at -102.
## Edit (branch SEED2, tip 52f625d21e, one commit)
- azt_scenarios.json, seed_minht "debug":
  before: `warp=mac_01:0 story=ch0_toad_town pos=150:20:455 padscript=wait60,A,wait90 msgspr loglevel=debug`
  after:  `warp=mac_01:0 story=ch1_start pos=150:20:455 padscript=wait60,A,wait150,A,wait150,A,wait150,A,wait150,A,wait150 msgspr loglevel=debug`
  (2 extra A presses cover a press that only ends the text print. The run stops at the first msgspr line, the until line.)
- Keep cap 45 and the until line `msgspr f\d+`.
## Run (budget: run 4 of 8 in lane SEED2)
- `python 3ds/tools/bench.py run seed_minht --row SEED2 --why "SEED3: story ch1_start gives MSG_MAC_Plaza_0066, 4 A presses reach the picture page"`
## Decision (hand back the first 4 msgspr lines and the result)
- `ok 0`: NpcSpriteData[0x99] is NULL at the talk (sprite.c:1401-1416). Cause (a) is proven. The oracle writes the fix page from the sprite load and free path.
- `ok 1 w 48 h 56` with img and pal not 0: the raster is found. The fault is in the draw. The oracle writes the fix page from msg_draw.c:990-1010.
- No msgspr line by the cap: hand back the last 3 `warp: scene` lines and the `padscript: done` line. Do not run again.
