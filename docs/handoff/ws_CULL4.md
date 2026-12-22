Model: Haiku. Worktree build3ds/wt/CULL4, branch CULL4 from main. Read ws_CULL1.md first (path list).
# CULL4: debug-menu switch "CPU cull off" (user: Sure)
Goal: one run on the console shows whether a CPU reject causes the vanishing geometry. Add an entry in the Debug tab of the Select menu (3ds/src/pm_options.c; the SETUP6 entry RW_SETUPF is the model; ids from 200 up hit range checks, see its commit) named "CPU cull off (GPU culls)". When on:
1. the ring triangle reject mask pm_gv_rejm (pm_gpu.c:237, used in nd_geom.c:291-297 gv_tri_core) is 0, so no triangle is rejected on the CPU;
2. the object box cull (nd_shape.c:563-592 nd_box_out, nd_box_out_view) never says out;
3. any other CPU skip of a triangle or draw from ws_CULL1 paths 1-9 is off too (the cull side stays: the GPU needs it).
The switch is a runtime value read in the hot path through one variable (no per-triangle function call; ARM11 rules: docs/handoff/hw_guidelines.md). It is not saved in the config; it resets at boot. Default off = the current behaviour, byte-equal draw state: a host unit runs both paths on recorded input and asserts the same output when the switch is off, and that no triangle is rejected when it is on. Build, `sh 3ds/pm test`, c0gate. Commit. No Azahar visual checks.
Hand back: hash, menu entry file:line, unit name, FACT/GUESS/OPEN.
