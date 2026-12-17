Model: Haiku (tool edits only: az_slot.sh, run_azahar.sh, bench.py; 1 host test). Branch TOOLDET6 from main 413ef5234a. Budget 8 starts.
# TOOLDET6: a frozen shot read under host load. Detect it as a tool fault, and run shot runs on an exclusive Azahar
## Facts (code read and the INTERP7 logs at 413ef5234)
- Game and walker are det under load: the failing fps60 pair has equal audiohash at f120-f360 and draws 87, seq 204-210 (FACT, INTERP7 kept a.log, b.log).
- Run a: 12 distinct h, md5s equal the good stored base (ec6f399b00 ...). Run b: all 12 shots h 53b94dc5 (FACT). The INTERP7 det row run:
  6 shots h 53b94dc5. INTERP8B fps60 run (E1a on): 12 shots h 2e181830, md5 4409802be2, with draws 87, seq 204-210, lost 0 (FACT,
  build3ds/wt/INTERP8/build3ds/azt/logs/spot_mac01_fps60_det.txt). So the frame drew, a new frame began and the copy landed: none of the 3 causes.
- det fixes the audio ticks (pm_main.c:432, :418). The audio hash is equal in all these runs (FACT): no game input differs.
- GUESS: under host load Azahar does not write the host-rendered target back to guest memory. The VRAM read (T5) and the DMA (TOOLDET3) both froze.
- bench.py E3 prints `hashes a 0/0 b 0/0` for that pair (FACT, base2_fps60.txt): shot_hashes (bench.py:2021) reads log_path, which is gone.
## Edits
1. bench.py shot_hashes (:2021-2029): read `Path(rec.get("shot_path","") + ".log")` first, then log_path. Also collect seq (`seq (\d+)`).
   New `frozen(rec)`: n >= 3 shot lines, 1 distinct h, 2 or more distinct seq. Return the text `frozen: <n> shots h <h> seq <a>-<b>`.
2. bench.py cmd_base after :2133: a frozen run gives `base <bench>: TOOL FAULT: run <a|b> <text>, not stored.`, bad += 1, continue.
3. bench.py cmd_cmp after the header print (:2724-2725): read the row run log (rr log_path, else build3ds/azt/logs/<scenario>.txt).
   A frozen run prints `cmp <bench>: TOOL FAULT: the row run is <text>. Run it again.` and returns 3. No DIFF lines.
4. az_slot.sh after :24 (one Azahar on the host for a shot run):
```sh
    if [ "${PM_AZ_EXCL:-0}" = 1 ]; then # TOOLDET6: hold every slot lock, run on slot 1 (shots read a frozen buffer under load)
        k=1; waited=0
        while [ "$k" -le "$AZ_SLOT_N" ]; do
            fd=$(azslot_fd "$k"); eval "exec $fd>\"\$AZSLOT_DIR/slot$k.lock\"" || return 1
            if flock -n "$fd"; then k=$((k + 1)); continue; fi
            [ $((waited % 30)) -eq 0 ] && echo "waiting for all azahar slots (exclusive, slot $k busy, waited $waited s)" >&2
            sleep 1; waited=$((waited + 1))
        done
        AZ_SLOT=1; AZ_EXCL=1; return 0
    fi
```
   azslot_release (:60-64): when AZ_EXCL is 1, close the fds of slots 1..AZ_SLOT_N, set AZ_EXCL=0, AZ_SLOT="". 5. run_azahar.sh:104: `( eval "exec $fdc>&-"; exec xvfb-run ...` becomes `( exec 7>&- 8>&- 9>&-; exec xvfb-run ...` (Azahar holds no lock).
6. bench.py: cmd_run after `s = scenario(...)` (:1398): `if re.search(r"\bshots\b", s.get("debug", "")): env["PM_AZ_EXCL"] = "1"`.
   cmd_base: `os.environ["PM_AZ_EXCL"] = "1"` next to :2090. Pop it next to :2109.
## Host test: 3ds/tests/azslot/run.sh (run by host.d/azslot.sh)
- Case X: a shell holds slot 2. An exclusive take waits. It gets slot 1 within 3 s after slot 2 is free. After release, a normal take gets slot 1.
- Seed: PM_AZ_EXCL unset in the exclusive shell takes a slot at once: case X fails. Print `azslot excl ok`. bench.py frozen(): 3 equal h
  with seq 1, 2, 3 gives frozen. 3 equal h with one seq does not.
## Gate (host load from busy loops; the excl rule makes the other slots wait)
1. Host tests PASS. Commit. 2. Start `nproc` busy loops in the background (`python3 -c "while 1: pass" &`, record the pids). Run `bench.py base spot_mac01_fps60_det --row TOOLDET6`
   and `bench.py base spot_mac01_det --row TOOLDET6`. Kill the pids. Each pair: two runs equal, stored, hashes 12/12 and 6/6.
3. A frozen run under exclusive Azahar: stop, hand back the TOOL FAULT line, do not run again. Hand back: commit, the 2 base lines, the hashes lines. Counter: equal det runs under load, 0 now (FACT), 4 after the gate.
