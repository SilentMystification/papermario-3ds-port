# ws_WINBG1: a battle keeps the room shroud (outside stays black in a room after a battle)
Model: Haiku (edits are given as snippets). Oracle: WINBG coach. Counters C1..C12: none. Worktree build3ds/wt/WINBG1, branch WINBG1.
Cause (FACT code read): a room hides the world with one global shroud amount (rooms.c:258-294 ramps it to 255, model.c:941 and :1238 skip shrouded models, background.c:198-255 draws the sky black). Battle fades (Focus, items, Life Shroom: player_events.c:292, :405) end at 0. btl_restore_world_cameras (16C8E0.c:1089) restores the cameras, not the shroud. Merlee coins (encounter.c:254-286) set every world model to the shroud tint and end at 0.
## Order (one commit per step, LF files, Edit tool)
1. Tool. 3ds/src/pm_warp.c: (a) line 1804 before `pm_log_prof_line("spmove: done f%u", f); st = 9; }` after `pm_log_prof_line("spmove: done f%u", f); st = 9; if (pm_debug_has("spmend")) boss_end("spmend switch"); }`.
   (b) Add above `void pm_warp_tick` (line 1993) and call `shroud_tick();` after `battle_hooks(f);` (line 2024):
```c
/* WINBG1 test switch shroudlog: the shroud amount (model.c ShroudTintAmt) at the battle edges */
static void shroud_tick(void) {
    static int on = -1, inb; static u8 left; u8 r, g, b, a;
    if (on < 0) on = pm_debug_has("shroudlog");
    if (!on) return;
    mdl_get_shroud_tint_params(&r, &g, &b, &a);
    if (get_game_mode() == GAME_MODE_BATTLE) { if (!inb) pm_log("btlshroud enter f%u amt %u", pm_frame_count(), (unsigned)a); inb = 1; left = a; return; }
    if (inb && get_game_mode() == GAME_MODE_WORLD) { inb = 0; pm_log("btlshroud exit f%u left %u now %u", pm_frame_count(), (unsigned)left, (unsigned)a); }
}
```
   (c) Add scenario `room_btl_shroud` to 3ds/tools/azt_scenarios.json (copy the shape of `xfer_door_kmr20_ndm`) and bench `room_btl_shroud` (kind azahar_stream, copy `btldim_star`) to 3ds/tools/bench_defs.json. This page allows both registry edits.
   debug: `preset=yard padscript=wait140,pos_300:30:-76,go_240_-76_100,A,wait260 battle battlef=560 spmove=0 spmend shroudlog loglevel=debug`. until: `btlshroud exit f\d+`. cap 45. first_marker `warp: kmr_20 entry 4`.
   expected_events: `btlshroud enter f\d+ amt 255`, `spmove: done f\d+`, `btlshroud exit f\d+ left 0 now 255`.
   Run 1 on this commit. Expect: enter amt 255 PASS, exit FAIL with the line `left 0 now 0` (this is the seeded fault: the gate fails on the unfixed tree).
2. Fix. src/battle/16C8E0.c: after line 29 add `BSS u8 SavedWorldShroud[4]; /* WINBG1: the room shroud (rooms.c:277) */`.
   In btl_save_world_cameras after `SavedWorldPlayerPosZ = playerStatus->pos.z;` add `mdl_get_shroud_tint_params(&SavedWorldShroud[0], &SavedWorldShroud[1], &SavedWorldShroud[2], &SavedWorldShroud[3]);`.
   In btl_restore_world_cameras after `playerStatus->pos.z = SavedWorldPlayerPosZ;` add `mdl_set_shroud_tint_params(SavedWorldShroud[0], SavedWorldShroud[1], SavedWorldShroud[2], SavedWorldShroud[3]);`.
   If the build reports an implicit declaration, add `#include "model.h"` after line 9.
3. Merlee. src/encounter.c: add `static u8 MerleeSavedTint[MAX_MODELS], MerleeSavedBgTint, MerleeSavedShroud[4]; /* WINBG1 */` above FadeBackgroundDarken (line 254).
   In its `if (isInitialCall) {` first: save `(*gCurrentModels)[i]->customGfxIndex` for i < MAX_MODELS (0 for a null model), `*gBackgroundTintModePtr`, and mdl_get_shroud_tint_params into MerleeSavedShroud.
   In FadeBackgroundLighten replace `mdl_set_shroud_tint_params(0, 0, 0, 0);` (line 281) with: for each non-null model `set_mdl_custom_gfx_set(m, MerleeSavedTint[i] & 0xF, MerleeSavedTint[i] >> 4);` (it calls PM_REC_BUMP, model.c:3504: never write customGfxIndex directly), then `*gBackgroundTintModePtr = MerleeSavedBgTint;` and `mdl_set_shroud_tint_params(MerleeSavedShroud[0], MerleeSavedShroud[1], MerleeSavedShroud[2], MerleeSavedShroud[3]);`.
   Run 2 after steps 2 and 3 (one build). Expect all 3 events PASS (`left 0 now 255`).
## Tests
- Every commit: `PM_LANE=WINBG1 sh 3ds/build.sh`, `sh 3ds/tools/nd_host_test.sh` (timeout 600000), `python 3ds/tools/c0gate.py <elf>` = 0 / 0 / 0 or the main value.
- Runs: `PM_ROW=WINBG1 PM_LANE=WINBG1 python 3ds/tools/bench.py run room_btl_shroud --row WINBG1 --why "<text>"`. Budget 8 starts. No byte base: the gate is the log line.
## You may edit to fix a failing test
- `enter amt` is not 255 (battle before the door ends): raise battlef in steps of 60 (GUESS 560 from the pad length, about 500 frames). Max 2 extra runs.
- No `spmove: done` or no exit line: send the log path to the oracle. Do not change the game code beyond this page.
## Stop and hand back
- Stop after run 2 passes, or after 3 oracle rounds on one cause. Step 3 is not run by the scenario (no Merlee coin drop): say so.
- SubagentHandback: commit hashes of steps 1 to 3, the two btlshroud exit lines (run 1 and run 2), c0gate values, host PASS. Delete this page in the last commit.
