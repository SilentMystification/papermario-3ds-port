Model: Haiku (2 bench.py lines, 1 log field, 1 host case; then fresh base pairs). Branch TOOLDET7 from main 603c5bd45b. Budget 8 starts.
# TOOLDET7: shots from Azahar's software renderer (the hardware renderer leaves the guest copy of the target unwritten)
## Facts
- The frozen h 53b94dc5 is the FNV-1a of 384000 zero bytes (FACT: shot_fnv, pm_shotchk.h:17-23, computed on the host). So the DMA copy
  lands (lost 0) and reads a target that holds only zeros, the value of the clear `C3D_RenderTargetClear(target, C3D_CLEAR_ALL, 0, 0)`
  (pm_gpu.c:379, :997, :2746, :3106, :3547), while draws_prev is 87 (mac_01) and the draw counts match the good run (FACT, sewerdim4_base.txt, INTERP7 logs).
  The same zero buffer comes in mac_01 det, mac_01 fps60 and the sewer: it is no scene picture.
- The read time is right: C3D_FrameBegin waits for the GX queue of the last frame (pm_gpu.c:3268), and dump_shot runs after it (:3274,
  :3440). The display transfer only reads the target. A late read gives the last frame (a new h per shot), not one h for 290 frames.
- GUESS: the hardware renderer keeps the draws in its host surface and does not write them back to guest memory in some runs. The guest
  copy keeps the clear fill. No guest read (CPU T5, DMA TOOLDET3) and no wait can force the write-back. The software renderer
  draws into guest memory, so a guest read is exact.
- Why the long scene: the mode holds for a whole run (sewer run a: 30 of 30 shots from seq 21; run b: 24 in a row). A 300-frame run
  has more time to enter it than the 6-shot window at seq 204-210 (GUESS).
- run_azahar.sh:81 already sets `graphics_api=${PM_GAPI}` with `\default=false`. Azahar graphics_api 0 = software (GUESS: Citra enum).
## Edits
1. bench.py:1402 after `env["PM_AZ_EXCL"] = "1"` on the same condition: `env["PM_GAPI"] = "0"  # TOOLDET7: shots from the software renderer`.
2. bench.py:2104: add `os.environ["PM_GAPI"] = "0"  # TOOLDET7`. bench.py:2125: add `os.environ.pop("PM_GAPI", None)`.
3. pm_shotchk.h: add `static inline int shot_zero(const unsigned char* p, unsigned n)` (1 when every byte is 0).
   pm_gpu.c:2396: append ` zero %d` to the format and `shot_zero(shot_lin, 240u * 400u * 4u)` to the arguments.
4. bench.py frozen() (:2038-2042): a shot read line with `zero 1` and draws above 0 returns `zero: shot <i> seq <s> draws <d>`.
## Host test (shotchk.sh case 5)
- A zero buffer gives shot_zero 1. One byte 0x01 at the last place gives 0. `-DSHOTCHK_FAULT3` (tests byte 0 only) fails case 5.
- A temp log with one `zero 1 ... draws 87` line gives frozen() a text. `zero 0` gives None.
## Byte content
- Every shot changes: the software renderer rasterizes other bytes than OpenGL. All stored bases need a fresh pair after the merge.
  Compare against an old base is not possible. Equal pictures are proven by equal pairs, not by the old base.
## Gate (exclusive Azahar; host load: `nproc` busy loops in the background, kill them at the end)
1. Build. `sh 3ds/tools/nd_host_test.sh` PASS. c0gate. Commit.
2. `bench.py base sewer_noitem_det --row TOOLDET7`: two runs equal, stored, 30 distinct h, no `zero 1`.
3. `bench.py base spot_mac01_det --row TOOLDET7` and `bench.py base spot_mac01_fps60_det --row TOOLDET7`: each two runs equal, stored,
   6 and 12 distinct h, no `zero 1`.
4. Report until_s of each run (runs.jsonl). A run past its scenario cap: stop and hand back (the cap is a page decision).
- A frozen or zero run under the software renderer: stop and hand back the TOOL FAULT line and the slot qt-config.ini graphics_api line.
Hand back: commit, the 3 base lines, until_s per bench. Counter: benches with a fresh equal pair, 0 now, 3 after the gate.
