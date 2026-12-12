# ws_BOX0: census of the box around a sprite with an imgfx anim (shiver), shaded map and plain map
Cluster BOXTRANS. Model Haiku. Counters C1..C12: none (a census row moves no counter).
User fact: a weak hammer on a block plays the shiver (src/77480.c:1563-1568, IMGFX_ANIM_SHIVER) and a box shows around Mario.
Code facts: the shiver draws through imgfx_appendGfx_mesh_anim (src/imgfx.c:1779-1825, nd_rec_ndev at :1823). In a map with sprite
shading the anim takes the shaded branch (src/imgfx.c:1792-1817, flag IMGFX_FLAG_80000 from src/sprite.c:462). isk_09 has shading
(src/world/area_isk/isk_09/main.c:13). Core 1 skips td[0] for a shaded tile 0 (3ds/src/nd_ds.c:214-220). Core 0 bakes it in tex_shaded0
(3ds/src/nd_tex_set.c:456-472). GUESS: the box is the anim draw with an opaque unit 0 or no alpha test. This row records the FACT.
## Edits (worktree build3ds/wt/BOX0, branch BOX0, start commit main, PM_ROW=BOX0 PM_LANE=BOX0; edit only these 4 files)
1. src/77480.c, appendGfx_player, insert before line 1563 `if (playerStatus->animFlags & PA_FLAG_SHIVERING) {`:
```c
        { /* BOX0: debug switch shiver=<F>: the shiver starts at draw frame F (the drec frame counter) */
            extern int pm_debug_value(const char* key, char* out, unsigned n); extern unsigned pm_frame_count(void);
            extern void pm_log_evt(const char* fmt, ...); extern int atoi(const char* s);
            static int shivF = -2;
            if (shivF == -2) { char v[12]; shivF = pm_debug_value("shiver", v, sizeof v) ? atoi(v) : -1; }
            if (shivF >= 0 && pm_frame_count() == (unsigned)shivF) { playerStatus->animFlags |= PA_FLAG_SHIVERING; pm_log_evt("shiver f%u", pm_frame_count()); }
        }
```
2. src/imgfx.c, imgfx_appendGfx_mesh_anim, after line 1822 (the `imgfx anim f%u` line). Keep line 1822 as it is.
   Add `shivcen f%u shaded %d rt %d fl %08x w %d h %d` with pm_log_evt, at most 12 lines per boot. `shaded` = 1 when the branch
   at :1792 runs. `rt` = state->renderType. `fl` = state->flags. w, h = ImgFXCurrentTexturePtr->tex.width, .height.
3. New 3ds/tools/azt.d/BOX0.json with 2 scenarios. Copy the form of 3ds/tools/azt.d/DEC0.json (kmr11_drec). Cap 30, deadline 25.
   - `shiv_isk09_drec`: debug `warp=isk_09:0 story=ch2_start det drec=238:6:4 shiver=240 shadecen loglevel=debug`,
     first_marker `warp: isk_09 entry 0`, until `drec f258 draws [1-9]\\d* bytes \\d+`.
   - `shiv_kmr03_drec`: debug `warp=kmr_03:0 story=ch0_toad_town det drec=238:6:4 shiver=240 loglevel=debug`,
     first_marker `warp: kmr_03 entry 0`, same until.
4. New 3ds/tools/bench.d/BOX0.json: 2 benches with the same names. Copy the form of 3ds/tools/bench.d/DEC0.json.
## Runs (1 build, 2 Azahar starts, budget 8)
`PM_LANE=BOX0 sh 3ds/build.sh`, `sh 3ds/tools/nd_host_test.sh` (timeout 600000), `python3 3ds/tools/c0gate.py <elf>`.
`python3 3ds/tools/bench.py run shiv_isk09_drec,shiv_kmr03_drec --row BOX0 --why "BOX0 shiver census"`.
Per bench: `python3 3ds/tools/drec_state.py census --all --bench <bench> --row BOX0 > build3ds/out/box0_<bench>.txt`.
## Pass (all must hold)
Build OK. Host PASS. c0gate calls 0 interp 0 state 0. Both runs reach the until-line. Each log has `shiver f240` and 1 or more
`shivcen` lines. A JSON or tool fault: fix it, note it in the commit. Any other failed item (for example no `shivcen` line):
send the log path to the oracle with SendMessage.
## Stop and hand-back
Commit the 4 files (one commit, delete this page in it). Do not run a base. SubagentHandback with:
commit hash; per bench the run log path, the drec.txt path, the census file path; the `shivcen` lines; for isk_09 the
`shadecen` lines of frames 236 to 260. Mark each value FACT with its file.
