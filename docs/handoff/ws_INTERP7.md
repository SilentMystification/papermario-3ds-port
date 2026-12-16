Model: Haiku (exact snippets; the walker race fix is a copy of 2 small tables, given below).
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
## Edit 1: pm_interp.c, walker copies of the slot table (the race fix)
- Add `static VSlot vslot_w[VSLOTS]; static int nvslot_w; static unsigned vdrop;` after :56.
- In vtx_lerp, after the loop and before `vlerped = ...` (:184): `memcpy(vslot_w, vslot, sizeof vslot); nvslot_w = nvslot;`
- In pm_interp_vfind (:162-170): read `vslot_w` and `nvslot_w` only. Do not read vslot or nvslot there.
- Remove `vlerped = 0;` from pm_interp_start (:127). Only vtx_lerp sets vlerped.
- In pm_interp_vtx (:153): when `nvslot >= VSLOTS`, do `vdrop++` before the return. Add `drop %u` with vdrop to the ivtx output (:185).
## Edit 2: imgfx.c, one pair helper for anim and wavy
- Add the field `u16 prevVtxN;` after prevVtx (:101). Set it to 0 at :468 and :498.
- Add above imgfx_appendGfx_mesh_grid (:1730):
  `static void imgfx_interp_pair(ImgFXState* state, const Vtx* cur, unsigned vn) { /* INTERP7 */`
  `    if (state->prevVtx != nullptr && state->prevVtxN != vn) imgfx_free_prev(state);`
  `    if (state->prevVtx == nullptr) { state->prevVtx = heap_malloc(vn * sizeof(Vtx)); if (state->prevVtx == nullptr) return;`
  `        memcpy(state->prevVtx, cur, vn * sizeof(Vtx)); state->prevVtxN = (u16)vn; }`
  `    pm_interp_vtx(cur, state->prevVtx, vn); memcpy(state->prevVtx, cur, vn * sizeof(Vtx)); }`
- Before: the INTERP2 block :1838-1851. After: `if (pm_interp_on > 0) imgfx_interp_pair(state, state->vtxBufs[gCurrentDisplayContextIndex], (unsigned)state->lastVtxIdx + 1u);`
- Before the last `}` of imgfx_appendGfx_mesh_grid (:1788): `if (pm_interp_on > 0 && state->lastAnimCmd == IMGFX_SET_WAVY)`
  `    imgfx_interp_pair(state, &imgfx_vtxBuf[state->firstVtxIdx], (unsigned)(state->lastVtxIdx - state->firstVtxIdx) + 1u);`
## Edit 3: nd_geom.c, the CPU path takes the lerped copy
- After the is_host block (:464-467): `if (src && pm_interp_repl) { const Vtx* r_ = (const Vtx*)pm_interp_vfind(src, n); if (r_ != src) { src = (Vtx*)r_; pm_gpu_kc_cut(); } }`
  Include pm_port.h if the symbols are not declared. Cost: one load and one branch per vertex load (hw_guidelines.md).
## Host test: extend 3ds/tools/pm_interp_vtx_test.c (run by host.d/interp2.sh)
- Case W: a 25-vertex slot, prev ob 0, cur ob 10, t 0.5: vfind gives ob 5. Case R: after pm_interp_start and one pm_interp_vtx of a
  new base (no lerp yet), vfind of the old base still gives the old lerped copy (walker table). Case D: 5 slots give vdrop 1.
- `-DVSLOT_FAULT` makes vfind read vslot and nvslot: case R must fail. interp2.sh runs the fault build and needs `bad [1-9]`.
## Gate (1 build, 2 Azahar runs)
1. Build. `sh 3ds/tools/nd_host_test.sh` PASS. c0gate.
2. `bench.py run spot_mac01_det --row INTERP7 --why "INTERP7 Native byte gate"`, then cmp with `--commit $(git merge-base HEAD main)`: all equal.
3. `bench.py run spot_mac01_fps60_det --row INTERP7 --why "INTERP7 key frames"`, then cmp: all shots of one parity (key frames, GUESS even) equal. Report both parities.
Stop: a failed step: hand back the output path. Pass: SubagentHandback with the commit, host line, 2 cmp results. Delete this page.
