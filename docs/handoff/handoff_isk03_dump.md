# Handoff: isk_03 fixed, the hang dump tool, open items

Read CLAUDE.md and docs/handoff/orchestrator_rules.md first. Delete this page when its open items are done.

## Rules from the user (all hold)
- The user's word that the console, network, FTP or netloader works is fact. A failed connect is a tool or command fault: read the tool and the code.
- Reply style: ASD-STE100. Agent team: Haiku coders; no Opus without permission. Do what is open; do not list it as a to-do.
- Pull files through the game (devupdate files get @sd/3ds/PaperMario/..., log, log --prev), not FTP.
- Console: `python3 3ds/tools/devlink.py 192.168.8.221 <devupdate args>`. Install: `push build3ds/lane-MAINB/pm_3ds.cia --switches "devupdate ..."`. A hung GPU keeps the old process: `reboot --wait 150` (about 40 s real time) first. Build: `PATH=/tmp/claude-1000/pybin:$PATH PM_ROW=MAINB PM_LANE=MAINB PM_DISC_ICON=1 sh 3ds/build.sh`.

## State (main 44f1d1ecff, console runs build 8190)
- isk_03 crash: FIXED on the console (user word). Cause: the flame mask GPU pass (22ccc28660 FLAMEGPU) hangs the N3DS GPU in draw 1 (a split run, build 8185: state list done, draw 1 stuck; buffers valid). Not a texture-unit fault (units were off). The pass uses 18 `call` in the vertex shader; pm4 and pm5 use none: prime suspect, unproven. The mask is on the CPU again (c19578e588 path, FLAMECPU 73e68d8927). The GPU pass is in git history (22ccc28660..a4c48ccab1); branch FLAMEGPU2 holds a trivial shader and pica_inline.py. Azahar does not model the hang.
- CPU flame step cost: not measured on the console (run `offcen`, read `flamecpu step N ticks T` in log.txt; GUESS 0.3-0.5 ms N3DS).
- Dump tool (kit DUMPALL on origin, 7cf220c): bounce-buffer file writes, GSP register reads as offsets from 0x1EB00000, a stuck GPU reads only 0x1EF00000..0xFF and 0x1EF00400..0x5FF (a read at 0x1EF00600 froze the whole console), no DMA on a stuck queue, host writer test, devupdate reboot treats the closed link as success. The register read at 0x1EF00400 is untested on a hang.
- Banner: logo cropped to its alpha box and centered (BANNER3); the banner tune is build3ds/out/song.wav (copy of /home/andrew/Desktop/song.wav, 5.85 s, no cut). OPEN: whether the 3DS banner format limits the tune length; whether it plays.
- Icon: the CIA holds the Twink Wink2 icon (verified by bytes). OPEN: the HOME Menu may show a cached old icon. Title version is 0 (rsf RemasterVersion 0, makerom has no -ver). A version bump is the next try if the user still sees the "1".

## Open
- User check on the console: banner centering, banner tune, HOME icon.
- Plain boot into isk_03 (user report): the build 8190 plain start (devupdate only) is the test. Candidate cause if it recurs: devupdate_launch_args() in libs/ctr-devkit/devupdate/devupdate.c takes the APT deliver argument with no age check.
- DESYNC (Star Sanctum lag), unmerged branches lane-c, ATTRACT, CARD, SCREEN, SFXLOSS, SHADE: ask the user.
- memcheck o3ds_xl margin 146-154 KB against the 256 KB safety (OVER since before this work).
