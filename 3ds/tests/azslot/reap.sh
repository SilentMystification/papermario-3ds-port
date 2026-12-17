#!/bin/sh
# TOOLDET10 host test of azslot_reap (3ds/tools/az_slot.sh), no Azahar, no flatpak. Fake processes carry pm_slots/slot<k>/ in their
# command line, as the Azahar of a slot does. Case 1: a process of slot 2 ends at TERM, a process of slot 1 is left alone. Case 2: a
# process of slot 2 that ignores TERM is stopped by KILL. Seeded fault: a process of slot 2 that the reap must not stop is checked
# after case 1 (a reap of slot 2 must not touch slot 1). Prints "reap test: ok" or "reap test: FAIL <check>".
set -e
cd "$(dirname "$0")/../../.."
ROOT=$(pwd)
T="$ROOT/build3ds/out/reap_test"
rm -rf "$T"; mkdir -p "$T"
fail() { echo "reap test: FAIL $1"; exit 1; }
. "$ROOT/3ds/tools/az_slot.sh"
PD="reaptest_$$"; export AZSLOT_PROC_DIR="$PD" # own folder name: the reap never matches a real Azahar slot of this PC

# case 1: slot 2 process (ends at TERM) and slot 1 process (must survive)
sh -c 'sleep 120; true' "$T/$PD/slot2/fake" & P2=$!
sh -c 'sleep 120; true' "$T/$PD/slot1/fake" & P1=$!
sleep 1
AZ_SLOT=2
azslot_reap || fail "case 1: reap of slot 2 returned rc $?"
kill -0 "$P2" 2>/dev/null && fail "case 1: slot 2 process still alive after reap"
kill -0 "$P1" 2>/dev/null || fail "case 1: slot 1 process was stopped by the reap of slot 2"
kill "$P1" 2>/dev/null || true
wait "$P1" 2>/dev/null || true
echo "case 1 ok"

# case 2: slot 2 process that ignores TERM (KILL after 10 s)
sh -c 'trap "" TERM; sleep 120; true' "$T/$PD/slot2/stubborn" & P3=$!
sleep 1
AZ_SLOT=2
azslot_reap || fail "case 2: reap of a TERM-proof slot 2 process returned rc $?"
kill -0 "$P3" 2>/dev/null && fail "case 2: TERM-proof process still alive after reap"
wait "$P3" 2>/dev/null || true
echo "case 2 ok"
echo "reap test: ok"
