Model: Haiku. Worktree build3ds/wt/CULL1, branch CULL1 from main 062f37fb50. If stuck on the same cause after 2 rounds: hand back with the exact file:line list read.
# CULL1: geometry vanishes on the console (user FACT, build ba08a09266, N3DS)
## Symptoms (user FACT, never doubt)
- mim_11: the gates disappear when the player gets close. The supports near the mansion entrance disappear too.
- Forever Forest: some bushes (not all) cull wrong. A transparent square is still visible.
- The user says the cause is larger than one fix. FORESTFX, FORESTFX2 (cull side sign) and LAG1W (winding cache) did not remove it.
## Task (code reading first, rule 1 and 2)
1. List EVERY path that can drop a triangle or a draw between the game display list and the GPU. For each give file:line and the exact condition:
   - the ring path triangle reject (pm_interp.c / kview, FORESTFX): out-under-both-views rule, wide mask, near and far plane tests;
   - clipping against the near plane and the guard band (a large triangle close to the camera);
   - the cull side and the cached winding per palette entry (include/nd_wind_batch.h, pm_gpu.c, LAG1W, WIND1);
   - any game-side or port-side frustum or bounding-sphere cull of models, entities, shapes (grep cull, frustum, bbox, sphere in 3ds/src and src);
   - interpolation pairing: a draw with no partner in the previous frame (skipped, or drawn with the wrong matrix?);
   - depth range, z-buffer precision and the depth test mode for the XLU square.
2. For the symptom "gone when too close" find which path depends on camera distance. Follow one gate model of mim_11 and one bush of flo_ from the display list to the draw call. Read the real values (matrices, w, plane results) in the host harness: feed recorded or synthetic input.
3. Write a host unit (sh 3ds/pm test --unit NAME) that builds a large triangle crossing the near plane and a model with a mirrored matrix, runs the reject and winding paths, and asserts the triangle is kept. The unit must fail on main if the cause is found, then pass after the fix.
4. Fix each path that can cause it (rule 1). No toggles, no workaround. Run `sh 3ds/pm build`, `sh 3ds/pm test`, c0gate. Commit each piece. No Azahar visual checks (rule 2).
## Hand back
One SubagentHandback: commit hash, the list of paths with file:line, which are fixed, which are OPEN, the unit names. Label every number FACT/GUESS/OPEN. Do not delete this page.
