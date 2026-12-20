# ws_ASSETS9: lite package (S9) and equivalence gate

Worktree: `sh 3ds/tools/wt_new.sh ASSETS9 main`. Haiku coder. Read docs/handoff/ws_ASSETS.md (steps S9, rules) first. User order: GET THE ASSET SPLIT DONE.
Goal: `PM_NOASSET=1` builds lite-n3ds and lite-o3ds (PM_HEADER orthogonal). package.sh makes the four variants. The lite 3dsx and cia hold no ROM asset bytes.
Tasks:
1. Write 3ds/tools/rom_scan.py (it does not exist): reads the ROM (path argument, not committed) and the pm_rom_keep / asset ranges (rom_pack.py or the S1 census), slides a 64-byte window over the ranges, reports how many windows appear in the given 3dsx or cia. Host test with a seeded file (a copied 64-byte asset window must be found; a clean file gives 0).
2. Make PM_NOASSET=1 build as the page says (lite includes, no romfs shape, PM_DISC_ART=0). Read build.sh, CMakeLists.txt, package.sh for the lite include path S4 left. Fix what keeps asset bytes in the lite output (run rom_scan on the lite 3dsx and cia: 0 windows).
3. Lite boot: the game must find the ROM in the user ROM folder by itself (no setting), and read unpacked data from sdmc:/3ds/PaperMario/data first (pm_rom_init, pm_setup); read the code and list what exists and what is missing. Implement the missing ROM auto-find (scan the ROM folder for a file with size 0x02800000 and the z64 magic, the FNV check from pm_os.c:212-216; region table for US now, entries for PAL/JP as data rows with their sha1 from checksum.sha1 where the game accepts them) with a host test.
4. Equivalence: spot_mac01_det of the lite build (data from the SD folder made by S5/pm_setup, or by the PC converter into the same folder) is byte-equal with the full build. This needs S5 (row ASSETS5 is running, branch ASSETS5): do tasks 1-3 first, hand back after them with commit, host line, rom_scan counts. Task 4 follows after ASSETS5 merges.
Hand back per group of tasks with commit hash, host line and gate values. Delete this page when S9 is complete (task 4 done).
