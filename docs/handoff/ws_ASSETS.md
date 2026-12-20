Model per step below (Haiku unless named). Worktree build3ds/wt/ASSETS, branch ASSETS. Touch no file of a row in flight: new files first, build.sh last.
# ASSETS: a "full" all-in-one build from the user's ROM and a "lite" build with 0 ROM bytes plus a first-time setup on the console
## Facts (code read)
- The game reads the ROM at run time from sdmc:/3ds/PaperMario/papermario.z64 (cwd pm_main.c:1220, pm_os.c:241-244) and keeps only the
  pm_rom_keep ranges packed in RAM (pm_os.c:277-299). Every build needs the user's ROM on the SD card now.
- ROM bytes in the binary now: 1006 .vtx, 56 .png and 48 .gfx includes in src (grep), resolved in ver/us/build/include (git-ignored, ROM-made).
  Generated, git-ignored: nd_gfx_tab.c, nd_ntab_descs.c, nd_imgfx_tab.c (from assets/us/imgfx), texkey_patch.h (from the map texture archives),
  nd_pso_tab.c (from src only) (build.sh:49, :140-144, :188-215). romfs:/shape/<map>.nds/.seam/.dlc come from baserom.z64 by nd_shape_conv.c
  (build.sh:153, read at nd_shape.c:147-226, pm_prefetch.c:66). The CIA banner uses a ROM picture unless PM_DISC_ART=0 (build.sh:56-62).
- ver/us/splat.yaml is committed: it gives the ROM offset of every asset segment.
- Console can convert: shapes (nd_shape_conv.c is portable C; it builds with -msse2 -ffp-contract=off for exact floats, build.sh:153: an ARM
  result must pass a byte compare), the asset arrays (a copy plus a byte swap from the ROM in RAM), texkey (texkey_bake.py logic in C).
  PC only: nd_gfx_tab.c and nd_ntab_descs.c (gen_gfx_tab.sh:3-4 compiles C sources with gcc). Peak RAM of each converter: OPEN (S1 measures).
## Steps (each a small row; the oracle writes the exact page of a step from the S1 census)
- S1 census: 3ds/tools/asset_census.py lists every object whose ninja deps name assets/us or ver/us/build, with its data bytes, the inputs of
  each GEN_FILES entry (the rk_*_reads.txt logs), the romfs file count and bytes, and the max RSS of nd_shape_conv. Output build3ds/out/assets_census.txt.
  Host test: a seeded deps file with one asset header is listed.
- S2 package.sh (new, 3ds/package.sh): copies the build outputs into build3ds/out/pkg/<variant>/sd/3ds/PaperMario/pm_3ds.3dsx and
  .../sd/cia/pm_3ds.cia plus a README for users. Variant "full" now. Host test: the tree list equals the expected list.
- S3 all-in-one: 3ds/tools/rom_pack.py packs the pm_rom_keep ranges of the user's ROM into romfs/rom.pak (never committed). pm_rom_init
  tries romfs:/rom.pak first. Gate: the rom FNV line of a pak boot equals that of an SD-ROM boot, then spot_mac01_det byte-equal.
- S4 romfill (Sonnet: one generator for 1110 includes with C types, sizes and a writable section; a wrong size breaks the link silently):
  3ds/tools/romfill_gen.py writes stub headers (same names, same sizes, zero bytes) into a lite include folder that shadows ver/us/build/include,
  and romfill_tab.c {symbol, ROM offset, size, kind} from splat.yaml. pm_romfill.c fills them at boot from the ROM in RAM. Gate: the FNV of
  every filled array equals the FNV of the compiled array of the full build (one log line per kind), then spot_mac01_det byte-equal.
- S5 shapes on the console: pm_setup.c runs the nd_shape_conv logic into sdmc:/3ds/PaperMario/data/shape/. The game reads the shape folder
  from one base path (romfs or data). Gate: the Azahar slot sdmc files equal the PC romfs files, byte for byte.
- S6 generated tables: the oracle decides from S1 (ship as data made on the console, or keep code-only parts). No step before S1.
- S7 stale data: 3ds/include/pm_assetfmt.h holds one format number per item. data/manifest.txt holds the item numbers and the ROM header FNV.
  A pure function decides the items to redo. Host test with a seed (an old number must redo that item only).
- S8 first-time setup: at boot, a stale or missing manifest starts pm_setup (bottom-screen progress, per-item redo), then the game.
- S9 lite package: build with PM_NOASSET=1 (lite includes, no romfs shape, PM_DISC_ART=0). Gate: 3ds/tools/rom_scan.py finds 0 windows of
  64 bytes of the ROM asset ranges in the .3dsx and the .cia. Then spot_mac01_det byte-equal with the full build.
## Rules
- User rule (2026-12-20): the lite version boots with any supported ROM placed in the ROM folder and finds it by itself (no setting). Regions: US now, PAL and JP to add. Repacking may run on the PC ahead of time or on the console at first-time setup. Test builds are the bundled (full) version; the lite version must be functionally identical to the full version once its content is unpacked (gate: S9 equivalence test, row ASSETS9; see ws_REGION1.md for the region work).
- User rule (2026-12-20): both header modes are needed: N3DS (pm64.rsf, extended memory, 804 MHz) and O3DS (legacy header, row O3DSCIA). Variables are orthogonal: PM_HEADER=n3ds|o3ds and PM_NOASSET=0|1. package.sh names the four variants full-n3ds, full-o3ds, lite-n3ds, lite-o3ds.
- User rule (2026-12-20): the unpacked assets may stay on the SD card (sdmc:/3ds/PaperMario/data/...). With the lite toggle (PM_NOASSET=1) they are removed from the CIA/3dsx and the game reads them from the SD card. With the toggle off (full build) the game keeps its packed copy but also reads the SD data folder first when it exists and its manifest is current (one base path: data first, then the packed copy). The same SD data folder serves the full and the lite build.
- No ROM, asset or derived byte is committed (rom.pak, data/, lite headers are build outputs). The ROM path stays the user's folder.
- Order: S1, S2, then S3 and S7 in parallel, then S4, S5, S6, S8, S9. Hand back each step: commit hash, host line, gate values.
