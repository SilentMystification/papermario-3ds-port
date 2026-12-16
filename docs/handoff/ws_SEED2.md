# ws_SEED2 (Haiku): Minh T first talk picture: one capture line, then the fix from the table
Worktree build3ds/wt/SEED2 from main, branch SEED2. PM_ROW=SEED2 PM_LANE=SEED2. Counters C1..C12: none.
## Code facts (FACT)
- First talk = MSG_MAC_Plaza_0066 (flower_gate.inc.c:525). Decoded from assets/us/msg/03_ToadTownPlaza.msg: it holds no ItemIcon.
  The picture is 4 [AnimSprite spriteID=0x0099 raster=34/30/33/30] codes with AnimDelay and AnimLoop.
  So the ITEM_ICON buffer D_80159B50 and the ITEM_ICON measure skip (msg.c:1849-1875) are not on this path.
- Sprite 0x99 = Bubulb (ANIM_Bubulb_Pink_Idle 0x990002, ver/us/build/include/sprite/npc/Bubulb.h:60). Rasters 0x22, 0x1E, 0x21 =
  EmbedIdle5, EmbedIdle1, EmbedIdle4 (assets/us/sprite/npc/Bubulb/SpriteSheet.xml:45-49). Anim EmbedIdle (index 0xA) uses them (:298-330).
- Draw: msg_draw.c:990-1010 calls spr_get_npc_raster_info (sprite.c:1401-1416). It reads NpcSpriteData[0x99]. If that is NULL nothing draws.
  The sprite is loaded by NPC_Bubulb (mac_01 npc.c:2240-2249, pos NPC_DISPOSE_LOCATION) with ExtraAnims Idle, EmbedIdle, Talk (:2093-2097).
- spr_load_npc_extra_anims (101b90_len_8f0.c:394-520) keeps only the rasters those anims use. A raster it drops points at copyEnd (:497-499),
  which gives a wrong width, height and image. EmbedIdle is in the list, so 0x1E, 0x21, 0x22 must be kept (GUESS: the port scan at :419-455
  sees them; its guards at :422 and :427 are port additions).
- Cause: OPEN between 3 paths. One log line decides.
## Order
1. src/msg_draw.c:996: add a debug line (switch `msgspr`, pm_debug_has, max 16 lines) after the spr_get_npc_raster_info call:
   `msgspr f<frame> spr <id> ras <idx> ok <ret> w <w> h <h> img <ptr> pal <ptr> loaded <NpcSpriteData[id] != 0>`.
   Declare `extern SpriteAnimData* NpcSpriteData[];` locally. Commit.
2. New scenario seed_minht (azt_scenarios.json and bench_defs.json, this page allows it): copy msgbox_talk (azt_scenarios.json:12256),
   debug `warp=mac_01:0 story=ch0_toad_town pos=150:20:455 padscript=wait60,A,wait90 msgspr loglevel=debug` (NPC pos FACT npc.c:2253;
   the stand point 30 units in front is a GUESS), until `msgspr f\\d+`, cap 25. One commit with step 1 if you like.
3. Build, `bench.py run seed_minht --row SEED2 --why "msgspr line"`. A run without a msgspr line: change only pos or the padscript, max 2 runs.
## Fix table (apply the row that matches the first msgspr line; then the gate)
- `loaded 0` or `ok 0`: the sprite is not loaded at the talk. Hand back the line (oracle decides the load point). Do not guess a fix.
- `ok 1` and w or h is 0 or above 64: the extra-anim scan dropped the raster. Hand back the line and the value of sawRaster for 0x1E..0x22
  (add them to the same log line, second commit).
- `ok 1`, sane w h (GUESS 16..48): the image path is wrong after the record. Hand back the line.
## Gate
- Host tests PASS, c0gate, build. The run ends on its until line. This row fixes nothing by itself: the oracle sends the fix as DIAGNOSE.
Stop: hand back the msgspr lines (SendMessage to the oracle in the launch prompt, then SubagentHandback). Keep this page.
