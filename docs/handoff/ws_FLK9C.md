Model: Haiku. Worktree build3ds/wt/FLK9C, branch FLK9C from main (88fb63b69f).
# FLK9C: finish the 2D key survey (user FACT: 2D flicker came from a recent key change; the speed gain stays)
Done in FLK9 (merged): image key (dc1e37b62f regression, b636d614a5), item and badge name text anchors, units flk9imgkey, flk9text, flk9box.
Open:
1. Scan EVERY call site of draw_box / PM_DRAW_BOX_AT / PM_ARECT and the frame, quad and fade draws (msg_draw.c 2188/2206/2208/2367, draw_box.c 706-754, hud/menu files, pause_*.c, battle menus, shop, status bar, save/load, title). For each site whose draw count can change between two steps (a list, a scroll, a fading set) with a SHARED site key: list file:line and what happens (pairs dropped = snap, or paired with another element = wrong motion). Write the table to docs/pipeline.md only if a rule changes; else put it in the commit message.
2. Add a unit for the fade quads and the msg frame/quad sets (same style as flk9box: own key per element passes, shared site key control fails).
3. Fix each site that fails with an own key (index or serial), keep the speed. Run build, `sh 3ds/pm test`, c0gate. Commit each piece. No console, no Azahar. Hand back: hash, sites fixed with file:line, units.
