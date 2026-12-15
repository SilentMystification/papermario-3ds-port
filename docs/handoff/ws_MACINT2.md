# ws_MACINT2 (no coder): Tayce T seam and interior background are ws_FADE2
Decision: do not start a coder for MACINT. Merge ws_FADE2. Then put the two user checks below on verify_list.md.
## (b) Interiors black out the background: yes (original game behaviour)
- FACT (git show 5c96b84683 -- src/world/script_api/rooms.c): the original RoomVisibilityToggleImpl line is
  `mdl_set_shroud_tint_params(0, 0, 0, alpha);`. It ramps the one world shroud to 255 on room entry.
- FACT: background.c:199 reads that shroud for the sky. At 255 the sky is black (background.c:251-253, bg_fill).
- FACT: rooms.c:278-284 ramps camera bgColor to 0 at the same time. So the original shows black around every interior.
- FACT: WINBG2 moved the ramp to RoomShroudAmt (rooms.c:277). The sky now stays. ws_FADE2 step 1 puts the original line back.
- The maps with the bgColor-only pattern (mac_01 npc.c:276, mac_04 rooms.c:8, sam_06 npc.c:306, kmr_02 npc.c:1417) need no own edit:
  they use the same RoomVisibilityToggleImpl ramp (GUESS: read only the four call sites named by the coder).
## (a) mac_02 Tayce T seam
- FACT: Tayce T is a room (mac_02 rooms.c:101-112, room model MODEL_cooking). On entry every model outside it gets ENV_TINT_SHROUD
  (rooms.c:264, mdl_group_set_custom_gfx with invertSelection true) and stops drawing at 255 (model.c:950).
- GUESS: the seam is the sky that shows through a gap between the interior wall models. On the N64 the same gap shows black (sky black,
  bgColor 0). After ws_FADE2 the gap shows black again. No model or draw path edit is planned for it.
- If the user still sees the seam after the FADE2 build: write a new row with the seam position. Do not reopen this page.
## User checks for verify_list.md (after the FADE2 merge)
1. Enter any house with a door (mac_02 Tayce T, Toad Town shops). The background goes black with the room fade.
2. Inside Tayce T house: no seam line shows.
Stop: delete this page in the commit that merges ws_FADE2.
