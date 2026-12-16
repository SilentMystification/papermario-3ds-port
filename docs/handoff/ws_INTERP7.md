Model: Haiku (merge, build, host tests, 1-2 Azahar runs; no code edit).
# INTERP7: vertex lerp for the wavy mesh, a race-free slot table, and the CPU vertex path
Worktree build3ds/wt/INTERP7 from main, branch INTERP7. PM_ROW=INTERP7 PM_LANE=INTERP7. Counters C1..C12: none.
## Facts (code read, main 9a69f8370e)
- The anim mesh already has the lerp (INTERP2): imgfx.c:1838-1851 calls pm_interp_vtx. pm_gpu.c:4054-4057 substitutes at a ring load.
- The wavy mesh (IMGFX_SET_WAVY: Kolorado hurt, Sushie, enums.h:5136) moves its vertices every step (imgfx.c:1898-1960, frameCounter).
  It draws in imgfx_appendGfx_mesh_grid (:1730-1788) from the shared imgfx_vtxBuf, 25 vertices (subdiv 4 x 4, :651-652). It has no lerp.
- nd_geom_vtx (nd_geom.c:456) takes the CPU path when gv_matrix_id is GV_NONE (:488). That path reads src direct, with no vfind.
- Race: pm_interp_start (core 1) sets nvslot = 0 (:126), and pm_interp_vtx writes vslot (:151-160) while core 0 walks the
  t = 0.5 frame and pm_interp_vfind (:162-170) reads vslot and nvslot. vtx_lerp (:172-186) runs under pm_wq_frame_slot (pm_nusys.c:172).
- The anim prevVtx is allocated once with the first vn (imgfx.c:1840-1846). A larger vn later overruns it.
## Done on branch INTERP7 (f4b74c60ac, 6442ec8ccf, c331821652)
- Edit 1: walker copies vslot_w and nvslot_w, vfind reads only them, vdrop counter (pm_interp.c).
- Edit 2: imgfx_interp_pair for anim and wavy (imgfx.c). Edit 3: vfind on the CPU vertex path (nd_geom.c:467-471).
- Host test: pm_interp_vtx_test.c cases W, R, D and the VSLOT_FAULT seed (host.d/interp2.sh).
## Result of gate 1 (branch tip 9a84303c16): a tool fault, not this row. Keep the 3 code commits. Edit no code.
- spot_mac01_det 6/6 equal (FACT). spot_mac01_fps60_det 0/12: all 12 shots have md5 4409802be2 (FACT, md5sum of
  build3ds/wt/INTERP7/build3ds/azt/shots/spot_mac01_fps60_det/INTERP7). TOOLDET4 run a on main c4e44e681 gave the same md5 for its 6 shots.
- The run log has no `ivtx` line (FACT, build3ds/azt/logs/spot_mac01_fps60_det.txt; pm_interp.c:196 writes it only when nvslot > 0).
  So no vertex slot is in this scene (GUESS). vfind never substitutes and nd_geom.c:470 never calls kc_cut. All 12 shots must be byte-equal.
- Keep kc_cut at nd_geom.c:470: the K copy replays the L lists, so a K frame after a lerped load must be walked.
## Gate 2 (start when TOOLDET4 is on main and the orchestrator says to merge main into INTERP7)
1. Merge main. Build. `sh 3ds/tools/nd_host_test.sh` PASS (interp2.sh with cases W, R, D and the VSLOT_FAULT seed). c0gate.
2. `bench.py cmp spot_mac01_fps60_det --row INTERP7 --commit $(git merge-base HEAD main)`: 12/12 equal. If no base exists at that
   commit, run `bench.py base spot_mac01_fps60_det` first.
3. All shots of one run have one md5, or the shot read line shows a frozen run: tool fault. Stop and hand back. Do not run again.
- A byte compare cannot prove the lerp: in a scene with a wavy or anim mesh the L frames change on purpose. The host test is the proof.
  Such a scene needs a new base after the merge.
Stop: a failed step: hand back the output path. Pass: SubagentHandback with the commit, host line, cmp result. Delete this page.
