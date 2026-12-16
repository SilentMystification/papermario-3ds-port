Model: Haiku (2 tool edits, 1 log edit, 2 host tests). Branch TOOLDET4 from main. Budget: 6 Azahar starts, 1 build.
# TOOLDET4: base pairs equal without luck (Azahar async file operations, a frozen shot run)
## Facts
- Slot config after a run: `async_fs_operations=true` (:129), `deterministic_async_operations=false` (:225) in pm_slots/slot1/config/
  azahar-emu/qt-config.ini (FACT). run_azahar.sh:78 copies the pinned 3ds/tools/azahar/qt-config.ini (both keys `\default=true`, :130, :226).
  run_azahar.sh:83 forces only async_shader_compilation. GUESS: an async file operation ends on host time, so the emulated time and the
  thread order depend on the host load. That gives cmds 1240 vs 1239 at f120 and other shots.
- det fixes only the FS1 skip, the interp skip and the audio ticks (pm_main.c:412, :432, :762, :793). The engine reads the DSP state
  (pm_dspaud.c:313 NDSP_WBUF_DONE, used at dsp_voice.c:239). GUESS: on emulated time this is det. AuCmd has no padding (pm_au2.h:40-44).
- The shot reads the render target colorBuf (pm_gpu.c:2372), not a display buffer (FACT). A frame with no draw keeps the old picture
  (:2744 clears only when drew). So 6 equal shots come from frames with drew 0, or from an Azahar read that is not current (GUESS).
## Edits
E1. New 3ds/tools/azcfg_det.sh. run_azahar.sh after :83: `sh 3ds/tools/azcfg_det.sh "$QC" || exit 8`.
```sh
#!/bin/sh
f="$1" # TOOLDET4: Azahar file operations end on emulated time, so a det run does not depend on the host load
sed -i -e 's/^async_fs_operations=.*/async_fs_operations=false/' -e 's/^async_fs_operations\\default=.*/async_fs_operations\\default=false/' \
  -e 's/^deterministic_async_operations=.*/deterministic_async_operations=true/' \
  -e 's/^deterministic_async_operations\\default=.*/deterministic_async_operations\\default=false/' "$f"
for l in 'async_fs_operations=false' 'async_fs_operations\\default=false' 'deterministic_async_operations=true' 'deterministic_async_operations\\default=false'; do
  grep -q "^$l\$" "$f" || { echo "azcfg_det: line $l missing in $f"; exit 8; }
done
```
E2. pm_gpu.c: `static unsigned draws_prev;` after :110. :3237 becomes `draws_prev = draws_frame; draws_frame = 0;`. Add
  `static inline unsigned shot_fnv(const unsigned char* p, unsigned n)` (FNV-1a 32 bit) to 3ds/include/pm_shotchk.h. :2394 before:
  `pm_log_evt("shot read dma q %u retry %d lost %d", qn, retry, lost);` after (pm_gpu_seq: :3211, add an extern above dump_shot):
  `pm_log_evt("shot read dma q %u retry %d lost %d draws %u seq %u h %08x", qn, retry, lost, draws_prev, pm_gpu_seq, shot_fnv(shot_lin, 240u * 400u * 4u));`
E3. bench.py: add "3ds/run_azahar.sh", "3ds/tools/azcfg_det.sh" to MEASURE_TOOLS (:1792). After :2117 print `base <bench>: hashes a <k>/<n> b <k>/<n>`.
## Host tests (sh 3ds/tools/nd_host_test.sh)
- New 3ds/tests/host.d/azcfg_det.sh: copy the pinned qt-config.ini to /tmp, run azcfg_det.sh: exit 0 and the 4 lines. Seeded fault:
  a copy without the deterministic_async_operations lines gives exit 8. Check that run_azahar.sh calls azcfg_det.sh.
- shotchk.sh case 4: equal buffers give equal shot_fnv. A change in the last byte gives another value. `-DSHOTCHK_FAULT2` (skip the last byte) fails it.
## Gate (exact; other slots may run, do not wait). base runs the merge-base build with the E1 tools, cmp the branch build (E2).
1. `python 3ds/tools/bench.py base spot_mac01_det --row TOOLDET4`: two runs equal, stored.
2. `python 3ds/tools/bench.py cmp spot_mac01_det --row TOOLDET4 --commit $(git merge-base HEAD main)`, twice: 6 of 6 equal each time.
   Each cmp log: 6 shot read lines, draws above 0, 6 distinct h.
3. `python 3ds/tools/bench.py base spot_mac01_fps60_det --row TOOLDET4`: two runs equal, stored.
4. The 4 spot_mac01_det logs give equal `audiohash` cmds at f120, f240 and f360.
- Stop and hand back: a step fails: stop. Hand back the output path and the shot read lines of the failing run. Do not run again. Pass: commit hash,
  the 4 results, the cmds values. Counter: equal det runs in a row, 0 now (FACT, base1.txt), 4 after the gate.
