Model: Haiku (one tool script edit, one host test edit, no build change). Branch TOOLDET5 (tip 6c18cbf890). Budget: 6 starts left of 8.
# TOOLDET4: base pairs equal without luck (Azahar async file operations, a frozen shot run)
## Facts
- Slot config before E1: `async_fs_operations=true`, `deterministic_async_operations=false` (FACT, slot1 qt-config.ini :129, :225).
  GUESS: an async file operation ends on host time, so emulated time and thread order depend on the host load (cmds 1240 vs 1239 at f120).
- The shot reads the render target colorBuf (pm_gpu.c:2372), not a display buffer (FACT). E2 logs draws, seq and h per shot.
- Result of E1 (both keys, f87bbe692d): both base runs stop with "game log silent for 10 s", 0 shots (FACT, build3ds/out/base_det2.txt).
  log.txt exists from the start but stays 0 bytes (FACT: build3ds/azt/logs/spot_mac01_det.txt 0 B; run_azahar.sh:122-125 sets gs at the
  file and counts silence by its size). The game opens log.txt (pm_log.c:414) and then writes nothing that reaches the host.
- GUESS: deterministic_async_operations=true runs the async request in place, and the waiting guest thread misses its wake (the setting
  is marked "may cause freezes"). The live log socket is non-blocking (pm_log.c:449 O_NONBLOCK), so a blocking accept is not the cause.
- Done on branch: E2 and E3 (4ec84e2d98), the shots_key fix (6c18cbf890), host test shotchk.sh case 4.
## Edit E1a: 3ds/tools/azcfg_det.sh, file operations synchronous, deterministic async left off
Replace the whole file:
```sh
#!/bin/sh
f="$1" # TOOLDET4 E1a: synchronous Azahar file operations (emulated time); deterministic async stays off (it froze the game, base_det2.txt)
sed -i -e 's/^async_fs_operations=.*/async_fs_operations=false/' -e 's/^async_fs_operations\\default=.*/async_fs_operations\\default=false/' \
  -e 's/^deterministic_async_operations=.*/deterministic_async_operations=false/' \
  -e 's/^deterministic_async_operations\\default=.*/deterministic_async_operations\\default=false/' "$f"
for l in 'async_fs_operations=false' 'async_fs_operations\\default=false' 'deterministic_async_operations=false' 'deterministic_async_operations\\default=false'; do
  grep -q "^$l\$" "$f" || { echo "azcfg_det: line $l missing in $f"; exit 8; }
done
```
- run_azahar.sh:84 comment becomes `# TOOLDET4 E1a: file operations on emulated time`.
- Host test 3ds/tests/host.d/azcfg_det.sh: the grep for the 4 lines expects `deterministic_async_operations=false`. The seeded fault
  becomes a copy without the `async_fs_operations` lines (`grep -v '^async_fs_operations'`): exit 8.
## Edit E1b: only when the E1a probe also stops with "silent"
- Use `async_fs_operations=true` and `deterministic_async_operations=true` (each with `\default=false`) in the script and the host test.
## Gate (exact; other slots may run, do not wait)
1. Build. `sh 3ds/tools/nd_host_test.sh` PASS. Commit.
2. Probe, 1 start: `python 3ds/tools/bench.py run spot_mac01_det --row TOOLDET5 --why "E1a probe"`. Need log_pass, 6 shots, 6 shot read
   lines with draws above 0 and 6 distinct h. "silent": do E1b, commit, run the probe once more. A second "silent": stop, hand back.
3. `python 3ds/tools/bench.py base spot_mac01_det --row TOOLDET5`: two runs equal, stored.
4. `python 3ds/tools/bench.py cmp spot_mac01_det --row TOOLDET5 --commit $(git merge-base HEAD main)`: the probe run 6 of 6 equal.
5. `python 3ds/tools/bench.py base spot_mac01_fps60_det --row TOOLDET5`: two runs equal, stored. Skip it when E1b used the start.
6. The 3 spot_mac01_det logs give equal `audiohash` cmds at f120, f240 and f360.
## Stop and hand back
- A failed step: stop. Hand back the output path and the shot read lines of the failing run. Do not run again.
- Pass: commit hash, E1a or E1b, the results of steps 2-6, the cmds values. Counter: equal det runs in a row, 0 now (FACT), 3 or 5 after.
