Model: Sonnet. Reason: the edit splits the stereo record at an off-screen pass and changes the right-eye replay (pm_gpu.c), and the coder must keep the eye state of the off pass exact. No capture run.
# ws_MENULAG2: 3D pause page switch: the right eye draws every off-screen window pass again
Worktree build3ds/wt/MENULAG2 from main, branch MENULAG2. PM_ROW=MENULAG2 PM_LANE=MENULAG2. Counters: none.
## Pass count (code read)
- FACT pause_tabs.c:480-518: a page switch sets the flip update on one page window at a time (old page down, then new page up).
- FACT pause_main.c:63-70, :391-427: the flip sets DRAW_FLAG_ROTSCALE for 5 frames (down) and 5 frames (up).
- FACT windows.c:325: a child window takes the flags of its parent (childFlags |= flags). So every window of the page subtree flips.
- FACT draw_box.c:763-775: each ROTSCALE window with contents is one off-screen pass (nd_target_begin, nd_target_end).
- FACT `grep -c .windowID src/pause/*.c`: partners 5, map 2, spirits 2, stats 1, badges 1, items 1. So at most 5 passes per frame (GUESS: each has contents).
- So the stereo record limits are not reached by the passes: SR_FB_MAX 32 binds (pm_gpu.c:2523) is above 5. Cause (b) is out.
## Cause (code read, FACT)
- pm_gpu.c:2513: an off pass starts with C3D_FrameDrawOn(off target) inside the open command list. No split.
- pm_gpu.c:2814 (pm_gpu_off_end) ends it with bind_main, which splits the list (:2733-2747).
- pm_gpu.c:2783-2790 (sr_replay): a recorded list that is not a main bind list (sr_fb[k].l) is queued again unchanged.
  So every off pass draws twice in stereo: once for the left eye and once more in the right-eye replay, into the same texture.
## Design
1. In pm_gpu_off_begin (pm_gpu.c:2513), when sr_on && !sr_over: call sr_split() before C3D_FrameDrawOn(gs.offs[i].rt). The off pass is now
   one list. Note the list address of that list at its end (the bind_main split, :2741) in a new table sr_off[SR_FB_MAX], count sr_offn.
2. In sr_replay (:2783-2790): skip an id 0x01 entry whose data[1] is in sr_off. Reset sr_offn where sr_fbn is reset (pm_gpu.c:2707).
3. Put the test "is this list an off list" in one pure function (host-buildable): int sr_is_off(u32 l, const u32* off, unsigned n).
4. Keep the eye: the off pass must draw with the same eye uniform in both forms. If the off pass reads eye_e (eye_put), the skip
   changes the right eye. Then put eye 0 at the off begin for both eyes. Write down which case holds, with file:line, in the commit.
## Host test (3ds/tests/host.d/menulag2.sh)
- sr_is_off finds a list in a table of 1, 5 and 32. It does not find a main bind list. Seeded fault: -DSROFF_FAULT returns 0. The case "found" fails.
## Gate (exact, 1 build, 2 Azahar runs)
- Build, nd_host PASS, c0gate.
- `bench.py cmp pause_spin_grab_det_w300_stereo_l --row MENULAG2 --commit $(git merge-base HEAD main)`: byte-equal.
- `bench.py cmp pause_spin_grab_det_w300_stereo_r --row MENULAG2 --commit $(git merge-base HEAD main)`: byte-equal (right eye).
May edit: pm_gpu.c (off begin, sr_replay, the new table), the new host test. A failed cmp: stop, hand back the output path.
Stop: gate passes, commit. Hand back: SubagentHandback with the commit hash, the host line, the two cmp lines.
