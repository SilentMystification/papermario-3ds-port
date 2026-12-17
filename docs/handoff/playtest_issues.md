# Playtest issues (running list; edit in place; delete an item when its fix is merged and the user confirms)
Format: id | issue | page | state (RUNNING/QUEUED)
16 WIDE-CHAPTER | New chapter screen stretched to widescreen | MERGED 948a9e7773 (WIDE1B; det 6/6, fps60 12/12, host chapw1 ok). User check: chapter card in wide, element positions (not read by picture). Not in a console build.
17 WIDE-INTRO | Game intro: background visible, no black letterbox bars in widescreen | row WIDE2 | RUNNING
18 SEAM | Visible seams between doors and buildings (Koopa Village, Kolorado house nok_02, other places); check the math | SEAM1 findings: decal bias grows as z^2 | QUEUED: oracle picks bias fix
19 KAMEK | Transparent rectangle around Kamek's attack in intro cutscene | row KAMEK1 | RUNNING
20 ISK02 | isk_02 background dim wrong; background not shown behind window (older build, unverified on current) | WINDOWS2 + STATELEAK case | RUNNING/QUEUED
21 MENUMEM | Bottom-screen menu: Select reopens on parent tab (Debug, cursor on Warp area), not inside the submenu; each submenu keeps its last row | 3ds/src/pm_options_ui.c:169 | QUEUED
22 INTERP10 | Everything that moves must be interpolated at 60 fps (texture scroll, msg bg, tattle bg, strip overlays) | row INTERP10 | RUNNING
23 STATELEAK | Class fix for dimming: walker state leaks into replay draws (8 sites, E1-E7) | ws_STATELEAK.md | QUEUED: Haiku coder next
24 SELECTDIM | Select menu (pause/options) grey screen: user says it may already dim. Unverified | read the code first (pm_options_ui.c and the grey path); fix only if no dim | QUEUED: Haiku coder reads the code
1 FADE | Level fades wrong: background doors do not fade (seen in many places). Find root cause and the same class (other background faults). Includes: Toad Town sewers background dims on item use, item block hit, and randomly while moving | ws_FADE.md | MERGED (6e73e8b8b3), in the N3DS build pushed 11:31. User check: door backgrounds fade, house background black, cutscene dims. No Azahar compare (base noise).
2 FIREFX3 | kkj_27 peach castle tunnel: candle flames missing (similar to Dry Dry Ruins fire). Open branch FIREFX2 | ws_FIREFX3.md | FIREFX5 DONE (e463a3c1ed): the candle record was refused by nd_r11_op (TEXTURE, GEOM ops) so nothing drew; host test pass, spot_mac01_det 6/6 equal; merging. User check: kkj_27 candle flames lit

4 FLICKER | tik_01 bricks (Electro Blooper) flicker 1x1/2x2; nok_02 flowers and cube flicker | ws_FLICKER3.md | tik_01 chosen first by the user. Oracle reads the texture pan wrap (dv -500 per frame, 12-bit field, two start forms). nok_02 waits.
5 MACINT | mac_02 Tayce T house seam | ws_WINDOWS.md | user chose mac_02 T house as test case; oracle plans the model tree dump and window mask, seam checked in the same pass
6 QUIZMO | Chuck Quizmo circle/X not aligned with widescreen on | ws_QUIZMO.md | MERGED (4d0e929a92), in the N3DS build. User check: Quizmo mark in widescreen.
7 SEED | mac_01 flower girl first talk: magical seed not shown in dialog box | MERGED SEED6 (widescreen clip u16 to s32: -20 became 65516, no strip drew; also fixes item icon and inline image in bubbles). Not in a console build yet. User check on next build: seed picture in the flower girl dialog (widescreen).
8 MERLIN | Merlin crystal ball still does not render properly | MERLIN2 DONE (1c9e3c8856), merging. User check: wide crystal ball shows the magnified room over the whole ball (cause was a guess)
9 MENULAG | 3D on: start menu laggy when switching pages | MENULAG3 code done on branch (aa500f49e2): left and right pause shots 40/40 byte-equal, but the skip count is 0 in that bench, so no proof it removes the lag; held on the branch. The lag cause needs a timing source (see user_questions)
10 WINDOWS | House background black, windows show the background | ws_WINDOWS.md | user chose mac_02 T house. Oracle plans the model dump and the window mask (new behaviour, user said yes).
11 DIMBG | Background dimming faults | MERGED: class cause FADE2; sewer dim fixed by SEWERFIX (adeed674b7): item combine left the texture-1-only flag set, walls drew tex0 x tex0. Covers item use, item block hit, random case. Not yet on the console.
12 TOOLDET | Test tool faults | MERGED: TOOLDET T1-T3, T5, TOOLDET3, 5, 6, 7B, 8. Shot runs take the whole Azahar host, frozen or zero shots are retried by the tool, bases repeat. OPEN: memcheck OVER 142-146 KB margin (undiagnosed).
13 ASSETS | Builds: no-assets 3dsx/cia, all-in-one installer, first-run ROM setup on console, stale-asset redo | ws_ASSETS.md | S1 census, S2 package.sh, S3 rom.pak, S7 manifest MERGED. S4 romfill (Sonnet, row ASSETS4) RUNNING. Queued: S5 shapes on console, S6 tables, S8 first-time setup, S9 lite package. Separate work.
14 INTERP3-HUD | HUD element rects and draw_number anchors at 60 fps | branch INTERP3 ff537a2f24 | MERGED (19e41b575a). Not in a console build. OPEN: vertex lerp design, pm_interp.c leaf-count rule, 11 other 2D rect files
15 CONSOLE | The user said no more console (2026-12-16). Last push: build of main 4f18820a7d at 11:31 (FADE2, QUIZMO2, INTERP2/5, INTERP3 part 1, BASENOISE2)
