Model: Sonnet (reason: new behaviour across background.c and model.c, a new draw pass with no vanilla form, a new door-walk scenario). The user said yes.
# WINDOWS: in a room the sky goes black, but the glass of the windows shows the sky (test: mac_02 Tayce T house)
## ROM facts (scratch reader /tmp/claude-1000/-home-andrew-Documents-GitHub-papermario-3ds-port/377cdb79-34ed-416f-ae41-f5dd52885c2d/scratchpad/wscr/*.py)
- Copy them to 3ds/tools/rom_shape/ (no ROM bytes). `python3 -I .../shape_tree.py ver/us/baserom.z64 mac_02_shape [model,...]`.
- The interior window is o325 (0x50) in cook_in (0x5A): render mode 0x0D (ALPHATEST), texture mac_mac_window3tif, 3 quads.
- mac_mac_window3tif is CI4 32x64. Palette index 0 (alpha 0) is one region at texels x 0-19 (beside the window shape).
  Index 1 (light grey, alpha 1) is 2 closed regions at x 20-29, y 16-25 and y 32-44: the glass panes.
- The opaque interior wall o320 (mac_mac_house6tif) lies 2-3 units behind each quad and covers it. So vanilla never shows the sky
  through a T house window: the glass is grey paint on a wall. The design must cut the wall behind the glass.
## Design (room mode = world context, bg texture, shroud lerp only: background.c flags == BG_BLEND_SHOULD_LERP)
1. New file 3ds/src/pm_roomwin.c (pure, host-built): `int pm_roomwin_on(int flags, int context, int bgtex)`,
   `int pm_roomwin_glass(const char* tex)` (table: "mac_mac_window3tif" gives 1, else -1),
   `void pm_roomwin_pal(const u16* src, int n, int glass, u16* frame_only, u16* glass_only)`: frame_only = src with the glass
   alpha bit cleared. glass_only = every alpha bit cleared except the glass entry (set). Colour bits stay.
2. background.c:240 case ENV_TINT_NONE/SHROUD: when pm_roomwin_on(...) is true, set `pm_roomwin_a = fogA`, set bgRoom = 1, break
   (no bgMix, no bg_fill). background.c:329: add `|| bgRoom` to the plain palette test.
3. model.c load_texture_impl, after make_texture_gfx (:1597): when pm_roomwin_glass(header->name) >= 0 and the format is CI,
   copy the palette twice in the heap (pm_roomwin_pal) and build 2 more bind lists with make_texture_gfx (frame_only, glass_only).
   Keep them by handle index (8 entries, cleared with the heap). 4. model.c:958: in room mode such a handle puts frame_only in rw[1].
5. render_models (model.c:2540 loop): in room mode, collect each queued model whose handle has variants (max 8). Queue 2 tasks.
   Set `ret->dist` after queue_render_task: pane pass 900000 (after the <= 800k group, before OPA 1M, model.c:4189-4230),
   fill 8500000 (after ALPHATEST 9M, before XLU 8M). Then set pm_roomwin_a = 0.
6. Pane pass: for each collected model, the same matrix ops as its record (R1/R2, nd_recs.c:35-40), the glass_only list,
   render mode Z_CMP|Z_UPD|CVG_DST_FULL|ZMODE_OPA|CVG_X_ALPHA|ALPHA_CVG_SEL|GBL_c1(G_BL_CLR_MEM,G_BL_A_IN,G_BL_CLR_MEM,G_BL_1MA)
   (nocol: nd_tmpl.c:309, alpha test: :303), G_AC_NONE, then the model list (form: water_gfx.c:13-21). The glass writes depth
   only. The wall behind then fails the depth test (GREATER, drec r 107 = ...61). The sky stays in the glass pixels.
7. Fill task: nd_pso_cyc(G_CYC_1CYCLE), geometry G_ZBUFFER, G_AC_NONE, rm G_RM_ZB_XLU_SURF/2, nd_pso_zsrc(G_ZS_PRIM),
   nd_val_primz(0x7FF0, 0) (water_gfx.c:14), prim 0,0,0,pm_roomwin_a, nd_rect_fill(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT), zsrc
   G_ZS_PIXEL. Path: nd_rect.c:342-345 (ZS_PRIM fill, prim alpha). Only clear-depth pixels turn black. Log `roomwin f<n> a <a> panes <k>`.
## Tests
- 3ds/tests/host.d/roomwin.sh (test main): window3 1, house6 -1, on(2,0,1)=1, on(3,0,1)=0, on(2,1,1)=0, on(2,0,0)=0, pal on 16
  entries (alpha, colour). Seed -DRW_SEED keeps the glass alpha in frame_only: must fail. Print `roomwin ok`.
- Gate (1 build, 2 runs after the base): `bench.py cmp spot_mac01_det --row WINDOWS --commit $(git merge-base HEAD main)`
  all equal (room mode is off outdoors). New scenario and bench mac02_thouse_det in one commit: warp=mac_02:0
  story=ch0_toad_town det, padscript to the door (outside point -162 -222, door centre -183 -243, FACT mtx.py ck_door), A, wait.
  Until `roomwin f\d+ a 255`. Base pair at the merge-base, then 1 row run with PM_DEBUG_ADD=drec=<F+2> (F: base until frame).
- Pass (step 7, mechanical, no pixel count: rule 2): drec has one draw with r 107 = 50503230 (depth only; src/model.c:846 nd_pso_rm c0|c1,
  nd_at.h:12, GBL_c1/GBL_c2 in include/PR/gbi.h:684-688: 40403230|10103230) before one draw with r 107 bit 12 clear and r 101 not 01010000.
  The recorded form is open: WINDOWS4 logs (model.c roomwin dl) show the pane display list is not in the ND device table (nd_ntab_find NULL,
  nd_gtab.c:70), so its draws take the generic list walk (nd_walk.c nr_call:209). Set the record form by code read, then this line.
## Seam (ws_MACINT2 a): no shared cause (a wall gap has clear depth: the fill keeps it black, as vanilla). Hand back: hash,
`roomwin ok`, the cmp line, the 2 drec lines, the drec register match result (no pixel count). Stop at the first fail.
