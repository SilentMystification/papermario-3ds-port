# ws_DEVSTATE: the game shows its devupdate state on screen (Haiku)
Worktree build3ds/wt/DEVSTATE, branch DEVSTATE (from ESCRESTART d44c45bb59). Read CLAUDE.md, then this page.
GOAL: the user cannot connect to the console and cannot tell why. The game must show and log the exact devupdate state.
FACTS (read): 3ds/src/pm_main.c dev_start (~955): returns at once when pm_debug_mode("devupdate")==0 && !devupdate_launched(); otherwise
devupdate_start(&dc), dev_up = rc==0, on failure pm_log_e("devupdate: start failed %08lx"). The panel text "Live log: On|waiting|Off" is built in
3ds/src/pm_log.c ~682-698 (separator row above the log panel). The Azahar log prints "devupdate: listening on <ip>:5050" from the kit.
TASK:
1. Add a state word: DEV_OFF_SWITCH (devupdate=off), DEV_START_FAIL (with the rc), DEV_LISTENING (with ip:port from gethostid), DEV_NO_NET (gethostid 0 or -1 after start).
2. Show it on the panel row next to "Live log": "Dev: listening 192.168.8.x:5050" / "Dev: off (switch)" / "Dev: failed 0000xxxx" / "Dev: no network". Refresh the ip each second or on change.
3. Log the same text once at boot at level 0 so it is always in log.txt, and again when it changes.
4. Host test for the text builder (3ds/tests/host.d), in the style of escmode.sh.
GATES: build, host tests (sh 3ds/tools/nd_host_test.sh), c0gate. No Azahar run needed except one start to see the line in the log (budget 1).
Commit changed files only, hand back with ONE message (hash, gate values). Do not touch ESCRESTART files except where the panel code overlaps.
