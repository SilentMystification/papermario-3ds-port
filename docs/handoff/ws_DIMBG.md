Model: none (no coder). The one port-only cause is fixed by FADE2 (branch FADE2 5203f0ebf0). The rest is vanilla data or OPEN.
# DIMBG: the dim reaches the models but not the sky (a), the sewers dim at random (b)
## Readers (FACT, main)
| reader | reads | file:line |
|---|---|---|
| sky fog | is_world_fog_enabled, fog colour, fogA = backgroundDarkness | background.c:190-194 |
| sky tint | *gBackgroundTintModePtr: NONE/SHROUD read ShroudTint R,G,B,Amt (model.c:3591), DEPTH/REMAP read remap params | background.c:196-212 |
| sky draw | bgMix (shroud fogA<255), bg_fill (fogA 255), palette lerp, bgRemap | background.c:240-280, :311-333 |
| models | mdl_shroud_model_amt = max(ShroudTintAmt, RoomShroudAmt), colour 0 when the room amount is larger | model.c:455-458, :950, :1247, :1314, :1381-1384 |
| items, sam_11 | mdl_get_model_shroud_amt (room included) | item_entity.c:919, :1161, sam_11 entity.c:19 |
| native shroud record | ShroudTintAmt via the record fog alpha | pm_gpu.c:4141, nd_recs.c:121, :249 |
## Writers (FACT, grep counts on main)
| writer | sites | reaches the sky |
|---|---|---|
| mdl_set_shroud_tint_params | 62 | yes, in tint mode NONE/SHROUD |
| mdl_set_room_shroud_amt (port only, WINBG2) | 2 calls: rooms.c:277, 16C8E0.c:1108 | NO: models only |
| mdl_set_remap_tint_params / depth | 21 / 5 | remap only in tint mode DEPTH/REMAP |
| *gBackgroundTintModePtr = | ApplyTint.inc.c:49 (8 scripts), FadeBackgroundDarken.inc.c:8, UnkBackgroundFunc3.inc.c:6, kmr_00 revival.c:48, kmr_02 npc.c:1367, encounter.c:263-297, level_up.c:801, player_events.c:266, :381, model.c:1968, :1983, :2008, :2034, :2044 | sets which group the sky reads |
| mdl_set_all_tint_type | 19 | NO: model.c:4030-4042 sets the models only |
| backgroundDarkness = | 7: background.c:55, state_pause.c:277, mim_10 npc.c:28, :61, mim_12 gate.c:11, :22, :79 | yes, only with world fog on |
| set_screen_overlay_params_back | 40 | yes: full-screen rect after the world (main_loop.c:219) |
## Class (FACT)
- The sky reads ShroudTintAmt. Models read max(ShroudTintAmt, RoomShroudAmt). RoomShroudAmt is the only dim state that the port added
  and the sky never reads. Every room ramp (rooms.c:277) and the battle restore (16C8E0.c:1108) dim the models and not the sky.
- Vanilla (7a9df943ad rooms.c) calls set_background_color_blend(0,0,0,alpha), the shroud setter. So vanilla dims the sky with the room.
- FADE2 removes RoomShroudAmt: on branch FADE2 every reader uses ShroudTintAmt (git grep FADE2: model.c:451). FADE2 covers this class.
- The flags switch has no case 5 (HAS_FOG|SHOULD_BLEND) at background.c:214-238. The first commit 7a9df943ad has the same switch (cases 0-4). Vanilla. No edit.
- REMAP scenes that tint the models and not the sky (mac_04 main.c:20-22, hos_05 intro.c:296, kmr_02 npc.c:1409-1410) do not set the
  bg tint mode. That is vanilla script data. No edit.
## (b) Sewers (OPEN)
- No dim writer is in src/world/area_tik (grep of 12 dim writer names in src/world/area_tik: 0 files). model.c:1969-1970 clears both amounts at each world load.
  A sewer dim needs a state that leaks in. The code read names none. Default: re-check after the FADE2 merge.
## Decision for the orchestrator
- Merge FADE2. Then the user names any cutscene (map, event) that still dims the models and not the sky, and the sewer room.
