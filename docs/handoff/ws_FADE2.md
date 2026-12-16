# ws_FADE2 (Haiku): room door fades leave the sky unfaded (WINBG2 regression)
Worktree build3ds/wt/FADE2 from main, branch FADE2. PM_ROW=FADE2 PM_LANE=FADE2. Counters C1..C12: none.
Cause (FACT, code read): rooms.c:277 writes `mdl_set_room_shroud_amt(alpha)` (WINBG2, 5c96b84683). The original line is
`mdl_set_shroud_tint_params(0, 0, 0, alpha);`. The sky reads only ShroudTintAmt (background.c:199 `mdl_get_shroud_tint_params`).
So a room door ramp blackens the models (model.c:455 max of both) but never the sky. The user sees the background stay on every door.
The same cause makes house interiors show the sky (ws_MACINT2 part b links here).
WINBG2 did this to keep the battle sky clear. Correct fix for that: zero the world shroud at battle start, after the save.
## Order (one commit, Edit tool, keep CRLF)
1. src/world/script_api/rooms.c:277. Before: `mdl_set_room_shroud_amt(alpha); /* WINBG2: ... */`. After: `mdl_set_shroud_tint_params(0, 0, 0, alpha);`
2. src/model.c:451-459. Delete the WINBG2 comment, `u8 RoomShroudAmt = 0;` and `mdl_shroud_model_col`. Keep one line:
   `static u8 mdl_shroud_model_amt(void) { return ShroudTintAmt; }`
3. src/model.c: replace every `mdl_shroud_model_col(X)` with `X` (lines 1315, 1382, 1383, 1384). Example before and after:
   `rBlend = ND_NR_RGBA(mdl_shroud_model_col(ShroudTintR), ...` becomes `rBlend = ND_NR_RGBA(ShroudTintR, ...`
4. src/model.c:1970 delete `RoomShroudAmt = 0;`. src/model.c:3587-3589 delete `mdl_set_room_shroud_amt`. Keep `mdl_get_model_shroud_amt`
   (callers item_entity.c:919, :1161, npc.c:993, sam_11/entity.c:19 stay). include/model.h:239 delete the `mdl_set_room_shroud_amt` line.
5. src/battle/16C8E0.c: delete lines 31-32 (`SavedWorldRoomShroud`, `extern u8 RoomShroudAmt`), :1088 and :1108. After line 1087 add:
```c
    mdl_set_shroud_tint_params(0, 0, 0, 0); /* FADE2: the room shroud is world state; the battle sky and models start clear. Restored at :1107 */
```
6. Grep gate: `grep -rn "RoomShroudAmt\|mdl_set_room_shroud_amt\|mdl_shroud_model_col" src include 3ds/src` prints nothing.
7. Replace 3ds/tests/host.d/winbg3.sh with 3ds/tests/host.d/fade2.sh (delete winbg3.sh). Same frame as winbg3.sh (awk extract of model.c
   setter, getter, mdl_get_model_shroud_amt; gcc -m32). Cases: (a) set (0,0,0,255): getter a 255 and model amount 255. (b) set 0: both 0.
   (c) `grep -q "mdl_set_shroud_tint_params(0, 0, 0, alpha);" src/world/script_api/rooms.c`. (d) in 16C8E0.c the line from step 5 is
   between `mdl_get_shroud_tint_params(&SavedWorldShroud` and `playerStatus->pos.x = NPC_DISPOSE_POS_X`. Print `fade2 ok`.
   Seeded faults (each must print FAIL): sed rooms.c copy back to `mdl_set_room_shroud_amt(alpha)`; sed the 16C8E0.c copy without the step 5 line.
## Gate (1 build, 2 Azahar runs)
- Build, `sh 3ds/tools/nd_host_test.sh` PASS (fade2 ok), c0gate.
- `bench.py run room_btl_shroud --row FADE2 --why "room ramp writes ShroudTintAmt; battle zeroes it"`. Pass: the log has
  `btlshroud exit f<n> left 0 now 255` (FACT: azt_scenarios.json:12735). Record the enter line value in the hand-back.
  You may edit only the enter regex in azt_scenarios.json:12727 to the value the run prints, if the exit line passes.
- `bench.py base spot_mac01_det --commit $(git merge-base HEAD main) --row FADE2`, then `bench.py cmp spot_mac01_det --row FADE2`: byte-equal
  (GUESS: the scene enters no room. A DIFF is a stop and hand back).
## Fix rules
- A failing grep gate: edit the named site only. A failing cmp or exit line: stop and hand back the output path (rule 5).
- Out of scope: Toad Town sewer dim (OPEN, oracle), Quizmo (ws_QUIZMO2).
Stop: gate passes, page deleted in the last commit. Hand back: commit hash, host line, the two btlshroud lines, cmp result.
