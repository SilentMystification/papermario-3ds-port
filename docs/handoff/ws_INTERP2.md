# ws_INTERP2 (Sonnet, reason: core 0 vertex path and the K copy rule): the pipe curl mesh at 60 fps
Worktree build3ds/wt/INTERP2 from main, branch INTERP2. PM_ROW=INTERP2 PM_LANE=INTERP2. Counters C1..C12: none.
## Cause (FACT, code read)
- The 60 fps frame interpolates matrices only: pm_interp.c:1-5 (leaf = dest Mtx*, MtxF), lookup pm_interp_find at nd_mtx.c:48 and
  nd_mtx_set.c:116 while pm_interp_repl is 1 (the t = 0.5 walk, pm_nusys.c:172).
- The pipe curl (IMGFX_ANIM_VERTICAL_PIPE_CURL, Pipe.inc.c:133) is a vertex animation. imgfx_mesh_anim_update writes new vertex
  positions into state->vtxBufs[gCurrentDisplayContextIndex] once per game step (imgfx.c:1419-1466). The draw records that buffer
  (imgfx.c:1822 nd_rec_ndev). The t = 0.5 frame loads the same vertices (pm_gpu_gvtx_load, pm_gpu.c:4023). So the curl moves at 30 fps.
- Not the cause: pm_interp.c:154-160 drops leaves only when a node's leaf count changes. imgfx_appendGfx_mesh_anim opens one node with one
  leaf per frame (imgfx.c:1784-1786). GUESS: the count is the same in every step.
- Second path (OPEN, needs the user's option value): Dynamic mode skips the t = 0.5 frame after a heavy step until 30 calm steps
  (pm_main.c:575-587, :793). The fps60 default is 0 = off (pm_options.c:15-17). In mode On (PM_FPS_ON) no skip happens. Not in this row.
## Design
1. pm_interp.c: a vertex pair table beside rtab. API (pm_port.h):
```c
void pm_interp_vtx(const Vtx* cur, const Vtx* prev, unsigned n); /* core 1, record time: cur is drawn this step, prev the step before */
const Vtx* pm_interp_vfind(const Vtx* v, unsigned n);            /* core 0, t = 0.5 walk: the lerped copy of v, or v */
```
   pm_interp_vtx copies n positions of cur and prev into a table slot (max 4 slots x 128 vertices, GUESS: the curl mesh vertex count;
   read header->vtxCount for the pipe anim and size the slots to it). pm_interp_lerp(t) fills a scratch Vtx copy per slot:
   ob = prev + t (cur - prev) (s16 rounding as imgfx.c:1428), tc and cn from cur. pm_interp_vfind returns the scratch when v and n match.
2. imgfx.c imgfx_mesh_anim_update: keep the previous step's positions in a per-state heap copy (alloc with vtxBufs, free at :468-495).
   Before :1419 copy the current buffer into it. imgfx_appendGfx_mesh_anim (:1822): when pm_interp_on > 0 call pm_interp_vtx.
3. pm_gpu.c:4023 pm_gpu_gvtx_load: first line `if (pm_interp_repl) vtx = pm_interp_vfind(vtx, n);`. When it returns a scratch, call
   pm_gpu_kc_cut() (pm_interp.c:86 uses it): the K frame must not be the copy of this L walk, it walks its own key vertices.
4. Host test 3ds/tests/host.d/interp2.sh: compile pm_interp.c table code with stubs. Cases: prev ob 0, cur ob 100, t 0.5 -> 50;
   n differs -> returns v; no pm_interp_vtx this step -> returns v. Seeded fault: lerp writes cur, must FAIL.
## Gate (1 build, 2 Azahar runs)
- Build, nd_host PASS (interp2 ok), c0gate.
- New scenario pipe_curl_interp (azt_scenarios.json, this page allows it): a map with a vertical pipe, fps60=1, a log line
  `ivtx f<n> slots <k> subst <m>` once per 60 frames from pm_interp_lerp. Pass: subst above 0 while the curl runs. Seeded fault run is not
  needed (the host test holds the seed).
- `bench.py base spot_mac01_det ...` then `bench.py cmp spot_mac01_det --row INTERP2`: byte-equal (det runs at 30 fps, no L walk).
## Fix rules
- A ring or copy fault in step 3: keep the substitution, fix the size check. Any other gate fault: stop and hand back the output path.
Stop: gate passes, page deleted in the last commit. Hand back: commit hash, host line, the ivtx line, cmp result.
