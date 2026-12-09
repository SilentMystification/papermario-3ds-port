# ws_DEVON: devupdate server always on in dev builds, default off in release builds (Haiku)
Worktree build3ds/wt/DEVON, branch DEVON (from QTMBUF). Read CLAUDE.md.
## Fact (user decision)
While we develop, the devupdate server must always start. A release build keeps it off by default. Today 3ds/src/pm_main.c:955 starts it only if the launch word or debug3ds.txt has `devupdate`, or devupdate launched the game: a game reopened from HOME has no switch, never calls socInit (line 965), and the console is not reachable from the PC.
## Task
1. Read pm_main.c:945-1000 (devupdate start, pm_debug_has, pm_debug_value, the `key=off wins over a bare key` rule in pm_log.c:279) and how the build tells a dev build from a release build (grep build.sh, CMakeLists.txt and 3ds/include for PM_RELEASE, PM_DEV, the "DEV band" / version text, PM_DISC_ART; the release rule is: a release package holds no game assets and no dev tools).
2. Make a dev build treat `devupdate` as on by default: pm_debug_has("devupdate") true unless the user wrote `devupdate=off` (launch word or debug3ds.txt). A release build keeps today's rule (off unless asked). Use one compile-time define set by build.sh (reuse the existing dev/release switch if there is one; do not add a new feature toggle if one exists). Keep livelog and audiostat as they are.
3. Check by code that the startup order still works (soc buffer, thread, no crash when the network is down: devupdate_start failure must not stop the boot).
4. Build (`PM_ROW=DEVON PM_LANE=DEVON sh 3ds/build.sh > build3ds/out/b.log`, python -> python3 on PATH), host tests (`PM_HOSTSEL=all sh 3ds/tools/nd_host_test.sh`), c0gate (`python3 3ds/tools/c0gate.py build3ds/lane-DEVON/pm_3ds.elf`). No console. No Azahar needed; if you use it (max 1) run via 3ds/run_azahar.sh.
5. Commit changed files. Hand back: commit, the define name, where release is set, gate values, and the CIA path.
