# ctr-devkit in the port (crash decision, devupdate, CIA)

Kit: git submodule `libs/ctr-devkit` (https://github.com/SilentMystification/ctr-devkit, MIT, pinned commit a2f67b7). After a clone: `git submodule update --init libs/ctr-devkit`.

## What is wired
- Build: `3ds/CMakeLists.txt` (block "CTRDK") builds `ctrdk_devupdate` from the kit sources and links it into `pm_3ds`. `3ds/build.sh` adds `libs/ctr-devkit/{include,devupdate,cmake}` to the code dirs; `3ds/tools/build_key.py` lists files of a submodule with the submodule's own git. Without the submodule checked out the build has no devupdate and no CIA. `PM_DEVKIT=0 sh 3ds/build.sh` builds the same without any kit code (a release build; change `PM_DEVKIT` only with a new lane or a source change: it is not part of the build key).
- CIA: `docker/Dockerfile.build` has makerom (built from source, pinned) and bannertool (pinned). CMake makes `pm_3ds.cia` from the same ELF and romfs as the 3dsx (`3ds/rsf/pm64.rsf`, New 3DS settings as the TTYD port). Output: `build3ds/pm_3ds.cia` (a lane: `build3ds/lane-<L>/`). Unique ID `0xFD960` (title `000400000FD96000`), product code `CTR-P-PM64`. Other IDs in use: kit `0xFD888 0xFD889 0xFD88C`, TTYD `0xFD886 0xFD887`. The banner is the kit's placeholder.
- Game: `3ds/src/pm_main.c` (`PM_DEVKIT`, `dev_start`): the dev server starts only when the launch has the switch word `devupdate` (launch argument, or `debug3ds.txt` on the SD card) or when devupdate itself relaunched the process. A plain launch from HOME starts nothing. A push ends the game through the normal clean exit (`pm_exit_request`, `pm_shutdown`, saves flushed) and APT starts the new build. Saves and options live in `sdmc:/3ds/PaperMario`; AM never touches them.
- PC: `ctrdk-devupdate.json` (folder names of the kit's tool) and `3ds/push_cia.sh`.

## Crash module: not linked (decision)
The port keeps its own handler (`crash_handler`, `pm_fatal_stop`, `pm_wdog.c`). Reasons: a thread has one exception handler, so the kit's cannot run next to it; the report holds port-only data (build id, `pm_mem_crash_line`, the registered game/audio/render/logic stacks, thread names, game loop phase and step count, the flash save flush, the log queue drain into `crash.txt`); the end of a crash is the port's own clean exit (thread end, `pm_shutdown`, return to HOME; `aptClearChainloader` for esc modes), and moving that into the kit's `on_exit_request` controller cannot be proven without console runs. Not gained: the kit's recovery mode (a crashed process stays reachable for `devupdate.py report`). After a crash the file is `sdmc:/3ds/PaperMario/crash.txt`; `devupdate.py log --crash` reads it while the process lives. A later step could call `devupdate_enter_recovery()` from the port's handler in dev builds; that conflicts with the rule "a crash ends in HOME", so it needs the owner's decision.

## How to push
First install of the title (once): copy `pm_3ds.cia` to the SD card and install it with FBI (or `python3 libs/ctr-devkit/devupdate/devupdate.py bootstrap --cia build3ds/pm_3ds.cia`), put the word `devupdate` into `sdmc:/3ds/PaperMario/debug3ds.txt`, start the title from HOME.
Then: `N3DS_IP=<ip> sh 3ds/push_cia.sh [game switches]` (or `--ip <ip> --cia <file>`). The script pushes, relaunches with `devupdate <switches>`, waits for the ping and prints the log tail. `python3 libs/ctr-devkit/devupdate/devupdate.py --ip <ip> ping|restart|log|files|queue ...` works as the kit README says; `files_dir` is `sdmc:/3ds/PaperMario/queue`.
The netloader path (`3ds/push_3ds.sh`, 3dslink) is unchanged and does not need the kit.

## Switches
`devupdate`: start the server (default off). Port 5050; no token set (LAN development only; anyone on the network can install a title while it runs).

## Not verified
Console: the CIA boot (memory mode, core 2, romfs), AM install over the running title, the relaunch. Azahar cannot do the APT relaunch (kit README).
