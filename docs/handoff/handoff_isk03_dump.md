# Handoff: isk_03 GPU hang, the dump tool, and the state of every agent

Read CLAUDE.md and docs/handoff/orchestrator_rules.md first. This page is the state at the end of the session. Delete it when its tasks are done.

## 1. Rules from the user (all hold)
- The user's word that the console, network, FTP or netloader works is fact for the whole task. Never name the user's setup as the cause of a failed connect. A failed connect is a tool or command fault: read the tool and the code.
- Reply style: ASD-STE100 Simplified Technical English. No apologies, no flattery, no humanizing words. Facts only.
- A list of faults from the user is queued as goal pages plus coders in the same turn. Run tests yourself. Do not wait to be prompted.
- Agent team: Haiku coders. Sonnet only with the user's explicit OK. No Opus without permission. Agent labels start with "[Haiku coder]".
- No new work starts until the user says so.
- The harness blocks `sleep` and polling in bash. Waiting loops go in a python script run in the background.
- Git: `git push` of the main repo is denied by the harness and by CLAUDE.md rule 7. A push of the ctr-devkit submodule is allowed by the rule `Bash(git -C libs/ctr-devkit push:*)` in `.claude/settings.local.json` (user word).

## 2. Console procedure (192.168.8.221)
- Link tool: `python3 3ds/tools/devlink.py 192.168.8.221 <devupdate args>` (waits up to 60 s for TCP 5050, then runs devupdate.py). Probe TCP 5050 and 5000, never ping.
- A hung GPU keeps the old game process alive ("GPU stuck, the process stays"). `restart`, `launch` and an install cannot replace it. Run `reboot --wait 150` first, then `restart "<switches>"`. Reboot is on by default in the kit (config `no_reboot` refuses it).
- A restart reads the log of the last run: check that the switches line holds your test word, or the log is stale.
- Install: `python3 3ds/tools/devlink.py 192.168.8.221 push build3ds/lane-MAINB/pm_3ds.cia --switches "devupdate"` (about 80 s).
- `powershell` is not installed on this PC, so `3ds/go.ps1` does not run. Pull the log and Luma dumps with `python3 3ds/tools/ftppull.py 192.168.8.221 n build3ds`. FTP on 5000 needs `ftpd` running (not while the game runs). Other SD files: python `ftplib`, port 5000, anonymous.
- Build: `PATH=/tmp/claude-1000/pybin:$PATH PM_ROW=MAINB PM_LANE=MAINB PM_DISC_ICON=1 sh 3ds/build.sh` (the python shim in /tmp/claude-1000/pybin may need a rebuild: it is a `python` that calls python3). Host tests: `PM_HOSTSEL=all sh 3ds/tools/nd_host_test.sh`. An empty libs/ctr-devkit stops a dev build (CMake FATAL_ERROR): run `git submodule update --init libs/ctr-devkit`.

## 3. The isk_03 hang
- `warp=isk_03:0` hangs the N3DS GPU at step 34 (frame ~34 after warp). The watchdog log: `gx n 7 cur 7 last 4 e4 id 01 <list addr> 00000f90 ...`. The stuck entry is the flame side pass list, size 0xf90. Azahar does not model the hang.
- Three console runs, same result: baseline (list at 0x1e9875b0 in the frame list), `flamelin` (list in linear FCRAM at 0x1432b400), `flame4` (stride-4 attribute 0). Neither the stride-1 attribute nor the list address is the cause. The cause is in the content of the pass: a register, an address, a vertex count, or the memory behind them.
- KPAFIX (mask copy to FCRAM by the GPU) did not fix it. KPAB's bounds audit found no out-of-bound read (flame mesh and attribute indices).
- The first `flame4` run on the console made it silent on the network (no route on 5050 and 5000). The user power-cycled it. The reason is open.
- Luma crash dumps on the SD card (/luma/dumps/arm11): 32 files, all older than the runs of this session. The newest two (31, 32) are "fs" process panics, dump 29 is a crash of the gsp system module (data abort, far 0xfffd2060). Today's hang wrote no new Luma dump. FACT only: a gsp crash file exists. OPEN: whether it relates to this hang (dated Dec 3).
- Lead: `hang/cpu.txt` of the first dump run says `linear free 0`. OPEN: the linear heap may have been full. A failed linear allocation in the dump writer is one reason for the empty files below.

## 4. The dump tool (user request: memory, registers, cache data, targeted grabs, full dump on request, in ctr-devkit so TTYD reuses it)
Goal page: docs/handoff/ws_HANGDUMP.md (four CHANGE sections). Delete it when done.
- Kit module: dump/dump.c, dump/parts.c, include/ctrdk/dump.h, dump_parts.h, devupdate/dump_cmd.c, crash/crash.c (CPU dump on every fault and hang), tools/ctrdk_dump.py, tools/ctrdk_pica_regs.py (724 register names from libctru registers.h).
- Parts: cpu, maps, gpulist, gpuregs, gsp, cache, sys, app, mem:<a>:<n>, phys:<a>:<n>, region:<name>[:off:len], hw:<a>:<n>.
- Commands: `devupdate.py dump list | now | full | <part>... [--out DIR] [--max N] [--sd]`. `now` = cpu gpulist gpuregs sys. `full` = everything, never the default; a fault or hang writes the small set unless the switch `dumpfull` or the config field `full_on_fault` is set. Default cap 4 MB, `full` uncapped (size line first). Safe read check before mem and phys.
- Host: `python3 libs/ctr-devkit/tools/ctrdk_dump.py report <dir> [--elf build3ds/lane-MAINB/pm_3ds.elf]` (CPU part with addr2line, GPU command list decode with address and vertex or index bound checks, cache view diff, hwregs). `grab <ip> <part>...` pulls named parts.
- Cache check: each region is read as the CPU sees it and as RAM holds it (GSP DMA, no flush before); a difference is unflushed data. If the GX queue is stuck, the RAM view is skipped with a note.
- PM64 side: 3ds/src/pm_hangdump.c/.h (devkit builds only), hook in 3ds/src/pm_wdog.c at "GPU stuck", flush notes in pm_gpu.c and pm_flame.c, CMake source list in 3ds/CMakeLists.txt (about line 561: dump.c, parts.c, dump_cmd.c).
- Memory: o3ds_xl margin 154 KB on main against the 256 KB safety (OVER on every lane before this work; the dump adds about 8 KB static; large scratch of 96 KB is linear and lazy).
- NOT verified on a console: the GSP shared-memory address (a guess removed, `gsp.txt` holds a note), the svc info types, the hardware register ranges (0x1EF00000 len 0x2000, 0x1EB00000 len 0x100, 0x1ED02000 len 0x100 come from the page), GX_RequestDma while the queue is stuck, hardware register bit names (empty table), the attribute stride bits and index type bit in the PICA decoder (guesses from the kit header), `phys:` parts (need a GPU scratch), the `app` part (not streamable).
- First console hang run with the dump (build 8180): the SD folder `/3ds/PaperMario/hang/` was half written: regions.txt 85 B, cpu.txt 160 B, stack.bin 4096, code_pc.bin 256, memmap.txt 875, parts.txt 58, queue.bin 112 are there; `list_e4.bin`, `hwregs.bin` and `hwregs.txt` have 0 bytes; state.txt, cachecheck.txt, sys.txt, threads.txt, gsp.txt and region_*.bin are missing. A copy is in build3ds/out/hangpull/ (gitignored). The live `dump now` of that run failed because the old game process was still running (`error 4 unknown command 10`).

## 5. State of git (main a36789cb9d, clean at the time of writing)
- Main holds, merged this session: HANGDUMP (ca515cc5e5), HANGHOST (7102dc37bb), HANGCMD (ae94abaa53), the kit pointer DUMPALL 16952f1, the CMake dump_cmd.c line, the settings.local push rule.
- ctr-devkit (libs/ctr-devkit, remote https://github.com/SilentMystification/ctr-devkit): only branch `REBOOTDEF` (39d33ec) is on the remote. Local only, push when ready: `DUMPALL` (16952f1, the merge of HANGDUMP 50463eb, HANGHOST 3c87a37, HANGCMD 94faa0a) and the newer work below. Command: `git -C libs/ctr-devkit push origin <branch>`.
- The console runs build 8180 (main a36789cb9d).
- STOPPED mid-task (the user asked to stop it): coder `a542820f5e60644a8` (HANGDUMP fix round). State: kit branch HANGDUMP has one new commit ffe926f ("writer robustness: rc lines, step logs, list-first order, timed hwregs"); PM64 branch HANGDUMP in build3ds/wt/HANGDUMP has uncommitted changes in 3ds/src/pm_hangdump.c, 3ds/logs/test_budget.csv and the kit pointer. Its last build exited 0 (margin 158 KB). c0gate, host tests and the writer-order test were not run. Its work is UNREVIEWED. To resume: SendMessage to `a542820f5e60644a8` (it resumes from its transcript) or review and finish by hand: `git diff` in build3ds/wt/HANGDUMP, `git -C build3ds/wt/HANGDUMP/libs/ctr-devkit show ffe926f`, commit, run tests, merge kit HANGDUMP into DUMPALL (in the main clone's libs/ctr-devkit), merge PM64 HANGDUMP into main, set the kit pointer, rebuild.
- The fix list the coder had: each file is written with fopen, fwrite, fflush, fsync, fclose before the next; order list_e*.bin, queue.bin, hwregs, cpu, then the rest; a failed file leaves `file X: rc N` in parts.txt; a failed linear scratch allocation writes `scratch: no linear memory` and goes on; one log line per step (`hangdump: step <name> start|done rc`); a host test for the writer order with a fake sink.
- Worktrees (build3ds/wt/<id>, branch <id>): HANGDUMP, HANGHOST, HANGCMD are this session's. Cleanup (rule 8) belongs to the orchestrator after the merge.

## 6. Work of the other agents (this and earlier parts of the session)
Merged into main: DEVSTATE (ctrdev state on the bottom screen, log.txt), DEVON (dev server on by default in dev builds, `devupdate=off` in the launch words or debug3ds.txt turns it off), ESCRESTART (START+SELECT mode 3 restart, dev builds), APTHOME (HOME and resume set the APT core 1 limit), KAMEKFX (dither maps to the threshold alpha test), WIDE (widescreen startup to file select), BANNER (transparent), ICON and ICONFIX (HOME icon = Twink wink frame Wink2.png), JINGLE and JINGLEFIX (HOME tune = first phrase of the chapter song, cut before the pause, factor from the BGM data, tools/bgm_len.py), KPAB (flame pass bounds, host test flamebounds, debug words flame4 and flamelin), KPAFIX, DRAWFIX, ISK03, EXITFIX, PMUPD (PM adapter for the ctr-devkit updater screen, DevUpdateScreen), the CMake check for an empty kit, reboot on by default in the kit (REBOOTDEF, 39d33ec).
Not merged, status:
- DESYNC (Bowser Star Sanctum scene lag, audio and picture desync): the early part is merged. The last commit 87861722cc (the memo key leaves out the prim and env colour a record sets) is NOT merged: it did not pay. The model memo is near its useful hit rate (about 56%). The scene costs about 5 ms per frame on the logic thread. A real gain needs cheaper model records. Measure with `pacestat prof` on the console. User request: find the inefficiency and move draw effects to the GPU.
- UPDDESIGN (the updater UI written once in ctr-devkit): done in the ttyd-3ds repo (branch UPDDESIGN eb19a696, worktree /home/andrew/Documents/GitHub/ttyd-3ds-UPDDESIGN). The ttyd-3ds session owns the merge. A missing test count (shotbottom) for the updater view is open and accepted.
- Open branches I did not touch: lane-c (SWEEP runner), ATTRACT, CARD, SCREEN (Dry Dry Ruins black background), SFXLOSS, SHADE (audio ticks during a load). Ask the user.
- Goal pages still on disk: ws_ISK03, ws_KPAFIX, ws_DESYNC, ws_UPDDESIGN, ws_WALKSRC, ws_GD7, ws_SHADE, ws_HANGDUMP. Delete each when its task is done (rule 9).
- build3ds/out/dispatch_state.md is out of date (it lists DESYNC and PMUPD as running). Update it from this page.

## 7. Open problem from the user: a plain boot goes into isk_03
The user said the CIA, started from HOME, boots into the isk_03 room and crashes. A cold start must load no scenario; scenarios are sent remotely only.
- Searched on the SD card: debug3ds.txt holds only `devupdate`; /3ds/ctrdk-launch-args.txt and ctrdk-nsboot.txt do not exist; options.ini has no warp; options.txt (version 1, old) holds `warp=mac_06:0`; queue/rest.txt is a list of kpa maps (not read at a normal boot, queue state travels in launch arguments).
- The log pulled after the report came from my own `restart` (build 8180, `warp=isk_03:0 loglevel=debug dumpfull`), not from a HOME boot. So it is not proven that a HOME boot takes the switches.
- Candidate: `devupdate_launch_args()` in libs/ctr-devkit/devupdate/devupdate.c accepts the system deliver argument (APT_ReceiveDeliverArg) with no age and no sender check. Only the file fallback has a 120 s window (300 s after an own NS reboot). A stale deliver argument could reach a later HOME start.
- Test: the user boots the CIA from HOME with no restart; pull `/3ds/PaperMario/log.txt` over FTP; read the `switches` line. If a warp appears, fix the argument path (require an age or a sender match, or a token the restart writes and the first read consumes) and add a host test. If it does not appear, the cause is something else: read the pulled log and the Luma dump for that boot.

## 8. Next steps, in order
1. Resume or finish the HANGDUMP fix (section 5). Run host tests and c0gate. Merge. Rebuild. Push the kit branches to origin.
2. Install the build, reboot the console, run `restart "devupdate warp=isk_03:0 loglevel=debug dumpfull"`, wait for "GPU stuck" in the log, then `dump now` (or `dump full`), or pull /3ds/PaperMario/hang/ over FTP.
3. Run `ctrdk_dump.py report` on the pull. Read the first BAD line and the cache part. Fix the named cause in code. Rerun the hang to confirm. Record the result in the bench database, not in prose.
4. Do the HOME-boot test of section 7.
5. Give the TTYD session the link note: link dump/dump.c and dump/parts.c (and devupdate/dump_cmd.c for the command), set CrashConfig.dump_dir, call ctrdk_dump_set_gpu for a GPU queue, register regions with ctrdk_dump_register, add providers with ctrdk_dump_add_provider. The user decides when TTYD takes the kit commit.
6. Then the DESYNC lag, the goal-page cleanup and the dispatch_state update.
