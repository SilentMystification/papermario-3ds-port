#!/bin/sh
# CTRDK: push the CIA to a console that runs the game with devupdate (ctr-devkit), relaunch it, and print the log tail.
# Usage (repo root): sh 3ds/push_cia.sh [--ip <addr>] [--cia <file>] [--no-log] [--] [game switches...]
#   --ip     console address (default $N3DS_IP)
#   --cia    the CIA (default build3ds/pm_3ds.cia; a lane: build3ds/lane-<L>/pm_3ds.cia)
#   --no-log do not read the log after the relaunch
# The switches go to the relaunched game as launch arguments (the word `devupdate` is added, so the next push works).
# The first install needs the title once: copy the CIA to the SD card and install it with FBI, or run
# `python3 libs/ctr-devkit/devupdate/devupdate.py bootstrap --cia <cia>` (3dslink to the Homebrew Launcher, press Y there).
# The game must have started with the switch word `devupdate` (debug3ds.txt on the SD card, or a devupdate relaunch).
# The 3dslink netloader path is 3ds/push_3ds.sh; it is unchanged.
set -e
cd "$(dirname "$0")/.."
ip=${N3DS_IP:-}
cia=build3ds/pm_3ds.cia
log=1
while [ $# -gt 0 ]; do
    case "$1" in
        --ip) ip=$2; shift 2 ;;
        --cia) cia=$2; shift 2 ;;
        --no-log) log=0; shift ;;
        --) shift; break ;;
        *) break ;;
    esac
done
[ -n "$ip" ] || { echo "push_cia: no console address (--ip <addr> or N3DS_IP)" >&2; exit 2; }
[ -f "$cia" ] || { echo "push_cia: no CIA at $cia (sh 3ds/build.sh makes it; PM_DEVKIT=0 builds none)" >&2; exit 2; }
[ -f libs/ctr-devkit/devupdate/devupdate.py ] || { echo "push_cia: git submodule update --init libs/ctr-devkit" >&2; exit 2; }
dev="python3 libs/ctr-devkit/devupdate/devupdate.py --ip $ip"
bn=$(sed -n 's/^#define PM_BUILD_STR "\(.*\)"/\1/p' 3ds/include/pm_build.h 2>/dev/null)
gh=$(sed -n 's/^#define PM_GIT_HASH "\(.*\)"/\1/p' 3ds/include/pm_build.h 2>/dev/null)
rc=0
$dev push "$cia" --switches "devupdate $*" --version-text "${bn:-?} ${gh:-?}" --wait 60 || rc=$?
if [ "$log" = 1 ] && [ "$rc" = 0 ]; then $dev log || true; fi
exit $rc
