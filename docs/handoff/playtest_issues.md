# Playtest issues (running list; edit in place; delete an item when its fix is merged and the user confirms)
Format: id | issue | page | state (RUNNING/QUEUED)
1 FADE | Level fades wrong: background doors do not fade (seen in many places). Find root cause and the same class (other background faults). Includes: Toad Town sewers background dims on item use, item block hit, and randomly while moving | ws_FADE.md | FADE2 code done (5203f0ebf0; host and room_btl_shroud pass); gate waits for BASENOISE (noisy spot_mac01_det base)
2 FIREFX3 | kkj_27 peach castle tunnel: candle flames missing (similar to Dry Dry Ruins fire). Open branch FIREFX2 | ws_FIREFX3.md | FIREFX4 (Haiku coder) RUNNING: host proof of the candle combine, no fix yet
3 INTERP | Mario entering a pipe runs at 30 fps (no motion interpolation). Parakarry shell shot reticle and aim line not interpolated to 60 fps | ws_INTERP.md | Parakarry: INTERP3 (Sonnet coder) RUNNING. Pipe: INTERP2 code done (abee27bbf5); INTERP4 (Haiku coder) fixes the gate scenario
4 FLICKER | tik_01 stage bricks (Electro Blooper battle) flicker between 1x1 and 2x2. nok_02 bush flowers flicker instead of animating; the cube flickers when moved | ws_FLICKER.md | capture ran; compare shows eq 0 on all records (tool fault suspected); oracle plans ws_FLICKER3.md
5 MACINT | mac_02 inside Tayce T house: seam. Inside of houses should black out the background | ws_MACINT.md | same cause as FADE2; no coder; user checks go on verify_list.md after FADE2 merge
6 QUIZMO | Chuck Quizmo circle/X not aligned with widescreen on | ws_QUIZMO.md | QUIZMO2 code done (759f9361be, host test passes); gate blocked by noisy base spot_mac01_det; BASENOISE coder on it
7 SEED | mac_01 flower girl first talk: magical seed not shown in dialog box | SEED2 stuck (3 candidate causes, no run allowed to diagnose); oracle plans SEED3
8 MERLIN | Merlin crystal ball still does not render properly | MERLIN2 DONE-unmerged (1c9e3c8856): host pass, 4:3 compare 8/8 byte-equal; user check after merge: wide crystal ball shows the magnified room over the whole ball
9 MENULAG | 3D on: start menu laggy when switching pages | STUCK: oracle plans ws_MENULAG2.md
10 WINDOWS | Going into a house: background black, except windows must still show the background (builds on FADE2; do not merge FADE2 before the window design) | oracle plans ws_WINDOWS.md | QUEUED
11 DIMBG | Many background dimming faults: cutscenes that dim the stage and the background do not dim the background. Fix the root cause class (all writers vs all readers of the dim) | oracle plans ws_DIMBG.md | QUEUED
