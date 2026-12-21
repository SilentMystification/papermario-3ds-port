# ws_REGION2: all decomp regions run on the 3DS port

Worktree: `sh 3ds/tools/wt_new.sh REGION2 main`. Haiku coder. Read ws_REGION1.md (census, options) and build3ds/out/region_census.txt (in main's out folder or the REGION1 results) first.
User (2026-12-21): all regions the decomp supports are now in ver/ (ROMs untracked, git-ignored). Make every one compatible with the 3DS port. For a PAL game the settings must offer the choice 25/30 fps game speed and 50/60 fps display.
FACT (read now, by magic and size): ver/Mario Story (Japan).n64 (41943040 bytes, magic 37 80 40 12 = byte-swapped .n64); ver/Paper Mario (Europe) (En,Fr,De,Es).n64 (67108864 bytes, magic 37 80 40 12; FACT (R2a): the PAL dump is the 64 MiB file and matches ver/pal/checksum.sha1 as it is, with no trim; the earlier note "41943040 bytes" was wrong); ver/纸片马力欧.z64 (41943040 bytes, magic 80 37 12 40 = z64; iQue). sha1 of the files as they are: JP 01c32f52..., PAL 7f29b70c..., iQue 387e2936...; expected (ver/*/checksum.sha1): pal 2111d392..., jp b9cca3ff..., ique 5c724685.... They differ because the dumps are in other byte order or padded.
Phases (hand back after each; commit per phase):
R2a ROMs: write 3ds/tools/rom_norm.py: detect the format by magic (z64, v64, n64), convert to big-endian z64, trim an all-padding tail only if the sha1 then matches, verify against ver/<region>/checksum.sha1, write ver/<region>/baserom.z64 (git-ignored). Report per ROM: format, size, sha1 before and after, match yes or no. If a ROM does not match any checksum (iQue, PAL 64 MB), say what it is (header title, version byte, region byte) and what the decomp expects. Host test with synthetic swapped files.
R2b decomp side: how was assets/us and ver/us/build made (docker pipeline: find the commands in the repo, build.sh, configure.py, the asset volume)? Run the same extraction for pal, jp, ique into assets/<region> and ver/<region>/build (git-ignored). Report what fails per region. Fix mechanical faults of the tools; never edit decomp source for this.
R2c port audit (read only, a table): every place of 3ds/ and src/ that is US-only for the port: build.sh and CMake ASSET_DIRS, gen_gfx_tab.sh, nd_gfx_tab/nd_ntab, rom_remap.h, pm_os.c ROM identity, romfill tables (S4), rom_pack ranges, map shape converter, text/charset sets, VERSION_ code classes from the census. Give a build matrix proposal: PM_REGION=us|pal|jp|ique through build.sh with its own assets dir, one binary per region first (O1). No code in R2c.
R2d PAL speed option (design only now): read how the port sets the game frame rate (the 30 fps game logic, 60 fps interpolation in pm_interp.c), what the decomp does for VERSION_PAL (25 fps logic, 50 Hz VI), and list the settings item places (pm_options.c). Propose: option 1 game speed 25 or 30 fps (PAL original or NTSC speed), option 2 display 50 or 60 fps. Which timers (VI, audio, text speed, cutscene timing) depend on it.
Hand back with the tables and counts. Do not touch the console.

## R2d-4 blocker: per-region rom_remap (parked)

1. The generator 3ds/tools/gen_rom_remap.py reads ver/us/splat.yaml only.
2. It hard-codes US ROM addresses: BLOCK 0x3169F0..0x800880, 0x1CC310, 0xE20110, 0xEA0900, ROM size 0x2800000.
3. It reads 3ds/rom_code_keep.txt, a US full-ROM trace list (RR1). No PAL or JP trace exists.
4. It keys drops on names: dead_*, copy_*, unk_1C84D30, and the CODE_OVERLAYS and GUARD lists.
5. Segment counts from splat.yaml: US 1032 named, PAL 1034, JP 1032.
6. Starts differ for 1001 shared names (PAL) and 1021 (JP). Only 3 shared names keep the same start.
7. US only (PAL missing): 28 names, for example dead_kzn_11_end, dead_flo_00, copy_1942C40.
8. PAL only: 30 names, for example pause_gfx_en/de/fr/es, titlemenu, ui/no_controller_*, heaps4.
9. A derive by name needs a per-region keep trace and a rule for each of the 58 name differences.
10. Status: parked, no code. Needs the PAL and JP full-ROM traces, or the user's word to derive without them.
