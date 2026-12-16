# ws_MERLIN2 (Haiku): mac_01 crystal ball picture covers the wide ball
Worktree build3ds/wt/MERLIN2 from main, branch MERLIN2. PM_ROW=MERLIN2 PM_LANE=MERLIN2. Counters C1..C12: none.
## Code facts (FACT)
- crystal_ball_gfx.c:91-97 draws the ball model into the z-buffer image with PRIM (248, 240, 240, 0) = word 0xFFBC. The port draws it as
  a zmark pass: nd_geom.c:225, zn = 2 x 32734 / 32767 - 1, mapped by gv_post (pm_gpu.c:4054-4060).
- :98-115 draws a 32 x 32 px rectangle (ulx - 8 .. ulx + 24) with G_ZS_PRIM depth 32734 (nd_rect.c:208) as a decal. Only the ball
  pixels pass. Its texels are a 32 x 32 grab of the frame at (ulx, uly), shown at 700 / 1024 texel per px (about 1.46 x zoom).
- The depth pair matches: both are 32734 / 32767 on the same z / w scale (pm_gpu.c:4050-4053 MERLON note). The grab flushes the open
  batch first (pm_gpu.c:3056) and keeps all 400 columns in wide (pm_gpu.c:3059-3060). x is converted to 2D at :88 (pm_wide_draw_x).
- Wide: the 3D view is 1.2 x the N64 size (viewport 296 x 200 grown to 320 x 240, cam_main.c:482-484 and :99) and the 3D x is drawn at
  1.25 x (pm_gpu.c:243-244). So the ball silhouette is 1.5 x as wide and 1.2 x as tall as on the N64 (physical px). The rectangle stays
  32 x 32 px 1:1 (pm_gpu_rect.c:83). The ball pixels outside the rectangle get the zmark but no picture.
- Cause (GUESS: the user did not describe the fault): the picture covers only the centre of the ball in wide. 4:3 has no grown view.
## Order (one commit, Edit tool, keep CRLF)
1. crystal_ball_gfx.c:113. Before: `nd_rect_scis((ulx - 8) * 4, (uly - 8) * 4, (ulx + 24) * 4, (uly + 24) * 4, G_TX_RENDERTILE, (ulx & 0x1F) << 5, (uly & 0x1F) << 5, 700, 700);`
   After (cx, cy = the ball centre, ulx + 8 and uly + 8; hx, hy = half sizes in px; dsdx, dtdy keep the texels per ball):
```c
        { const s32 w = pm_wide_cam(camera), cx = ulx + 8, cy = uly + 8; /* MERLIN2: wide ball is 1.5 x wide, 1.2 x tall */
          const s32 hx = w ? 24 : 16, hy = w ? 19 : 16, dx = w ? 467 : 700, dy = w ? 583 : 700; /* 700 / 1.5, 700 / 1.2 */
          nd_rect_scis((cx - hx) * 4, (cy - hy) * 4, (cx + hx) * 4, (cy + hy) * 4, G_TX_RENDERTILE,
                       (ulx & 0x1F) << 5, (uly & 0x1F) << 5, dx, dy); }
```
   The texel origin stays as :113 (same 21.9 texels across, FACT: 48 x 467 / 1024 = 21.9 = 32 x 700 / 1024). w 0 gives the old words.
   pm_wide_cam is cam_main.c:14 (wide only; Fullscreen does not grow the view). Add `s32 pm_wide_cam(Camera* c);` to include/functions.h after :197 if grep finds none.
2. Keep the bound test at :111 as is.
3. Host test 3ds/tests/host.d/merlin2.sh: the 6 values above as a pure function of (w) extracted by awk from crystal_ball_gfx.c, or a copy
   in the test with a grep that the source holds the same constants. Cases: w 0 -> (16, 16, 700, 700), w 1 -> (24, 19, 467, 583).
   Seeded fault: w 1 constants equal to w 0, must FAIL. Print `merlin2 ok`.
## Gate (1 build, 2 Azahar runs)
- Build, nd_host PASS, c0gate.
- `bench.py base merlon_in_nowide_pic --commit $(git merge-base HEAD main) --row MERLIN2`, then cmp: byte-equal (4:3 unchanged).
- `bench.py run merlon_in_pic --row MERLIN2 --why "wide ball rectangle"`: the run ends on its until line. Do not compare it (expected change).
## Fix rules
- nowide DIFF: stop and hand back the output path. Do not change the depth or zmark code in this row.
Stop: gate passes, page deleted in the last commit. Hand back: commit hash, host line, cmp result. User check (verify_list): Merlon's
crystal ball with Widescreen on shows the magnified room over the whole ball.
