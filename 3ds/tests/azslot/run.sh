#!/bin/sh
# AZSLOT host test (no Azahar, no flatpak): dummy commands take a slot from 3ds/tools/az_slot.sh. Five parallel dummies, each holds
# its slot 3 s: all 5 start and end, at most 3 overlap, 3 do overlap, the 4th and 5th wait with the status line. Second case: a
# dummy killed with SIGKILL while it holds a slot frees it (flock frees on process death). Prints "azslot test: ok" or
# "azslot test: FAIL <check>".
set -e
cd "$(dirname "$0")/../../.."
ROOT=$(pwd)
T="$ROOT/build3ds/out/azslot_test"
rm -rf "$T"; mkdir -p "$T/rec"
export PM_AZSLOT_DIR="$T/slots" PM_AZ_SLOTS=3 AZSLOT_POLL=0.05 # the take retry step (default 1 s)
fail() { echo "azslot test: FAIL $1"; exit 1; }
# A holder keeps its slot until the file $T/release exists (an event, not a 3 s sleep). HOLD=0: no hold.
cat > "$T/dummy.sh" <<'DUM'
#!/bin/sh
. "$ROOT/3ds/tools/az_slot.sh"
azslot_take || exit 11
echo "start $AZ_SLOT $(date +%s%N)" >> "$T/rec/$1"
if [ "${HOLD:-x}" != 0 ]; then
    n=0; while [ ! -f "$T/release" ] && [ $n -lt 600 ]; do sleep 0.05 7>&- 8>&- 9>&-; n=$((n+1)); done # the child does not inherit the slot: a killed holder frees its slot at once
fi
echo "end $AZ_SLOT $(date +%s%N)" >> "$T/rec/$1"
azslot_release
DUM
export ROOT T

# Five parallel runs. Each writes its status (stderr) to rec/<n>.err. The release file is closed until three starts are seen.
rm -f "$T/release"
for i in 1 2 3 4 5; do sh "$T/dummy.sh" r$i 2>"$T/rec/r$i.err" & done
n=0; while [ "$(cat "$T"/rec/r* 2>/dev/null | grep -c '^start ')" -lt 3 ] && [ $n -lt 600 ]; do sleep 0.05; n=$((n+1)); done
n=0; while [ "$(cat "$T"/rec/r*.err 2>/dev/null | grep -c 'waiting for azahar slot')" -lt 1 ] && [ $n -lt 600 ]; do sleep 0.05; n=$((n+1)); done
touch "$T/release"
wait
for i in 1 2 3 4 5; do
    grep -q "^start " "$T/rec/r$i" || fail "dummy r$i did not start"
    grep -q "^end " "$T/rec/r$i" || fail "dummy r$i did not end"
done
cat "$T"/rec/r? | awk '$1=="start"{print $3, 1} $1=="end"{print $3, 0}' | sort -k1,1n -k2,2n > "$T/events.txt"
maxov=$(awk '{ if ($2==1) c++; else c--; if (c>m) m=c } END{print m+0}' "$T/events.txt")
echo "5 dummies, 3 slots: max overlap $maxov (events in $T/events.txt)"
[ "$maxov" -le 3 ] || fail "overlap $maxov > 3"
[ "$maxov" -eq 3 ] || fail "overlap $maxov, want 3 (the slots were not all used)"
waits=$(cat "$T"/rec/r?.err | grep -c "waiting for azahar slot" || true)
[ "$waits" -ge 1 ] || fail "no waiting status line on stderr"
echo "status lines on stderr while waiting: $waits"
# Slots used: the lock files exist and no slot is held after the runs (a free lock is taken with flock -n).
for k in 1 2 3; do
    [ -f "$T/slots/slot$k.lock" ] || fail "slot $k lock file missing"
    flock -n "$T/slots/slot$k.lock" true || fail "slot $k still held after the runs"
done

# Killed holder: a dummy takes slot 1 of 1 and is SIGKILLed; the next dummy must get the slot at once.
rm -rf "$T/slots" "$T/rec"; mkdir -p "$T/rec"; rm -f "$T/release"
export PM_AZ_SLOTS=1
sh "$T/dummy.sh" k1 2>/dev/null &
kp=$!
n=0; while ! grep -q '^start ' "$T/rec/k1" 2>/dev/null && [ $n -lt 600 ]; do sleep 0.05; n=$((n+1)); done
kill -9 "$kp" 2>/dev/null || true
wait "$kp" 2>/dev/null || true
kout=$(HOLD=0 timeout 20 sh "$T/dummy.sh" k2 2>&1) || fail "after a killed holder the next dummy did not get the slot: $kout"
grep -q "^end " "$T/rec/k2" || fail "dummy k2 did not end after the killed holder"
echo "killed holder: the next dummy took the slot and ended"
# Case X (TOOLDET6): an exclusive take (PM_AZ_EXCL=1) holds every slot. A holder keeps slot 2 until the file xrel exists: the exclusive take
# waits (its status line), gets slot 1 within 3 s after the release, and a normal take after the release gets slot 1.
# Seed: PM_AZ_EXCL_TEST=0 (a normal take in the exclusive shell) takes slot 1 at once: case X fails.
rm -rf "$T/xslots"; mkdir -p "$T/xslots"; rm -f "$T/xrel"
export PM_AZSLOT_DIR="$T/xslots" PM_AZ_SLOTS=3
cat > "$T/xexcl.sh" <<'XEX'
#!/bin/sh
. "$ROOT/3ds/tools/az_slot.sh"
PM_AZ_EXCL=${PM_AZ_EXCL_TEST:-1} azslot_take || exit 11
echo "took $AZ_SLOT $(date +%s%N)"
azslot_release
XEX
cat > "$T/xnorm.sh" <<'XNO'
#!/bin/sh
. "$ROOT/3ds/tools/az_slot.sh"
azslot_take || exit 12
echo "normal $AZ_SLOT"
azslot_release
XNO
export ROOT
sh -c 'exec 8>"$PM_AZSLOT_DIR/slot2.lock"; flock 8 && date +%s%N > "$T/xhold"; n=0; while [ ! -f "$T/xrel" ] && [ $n -lt 600 ]; do sleep 0.05; n=$((n+1)); done' &
n=0; while [ ! -s "$T/xhold" ] && [ $n -lt 600 ]; do sleep 0.05; n=$((n+1)); done
xs=$(cat "$T/xhold" 2>/dev/null || echo 0)
[ "$xs" -gt 0 ] || fail "case X: holder did not take slot 2"
sh "$T/xexcl.sh" > "$T/xout" 2> "$T/xerr" &
xp=$!
n=0; while ! grep -q 'waiting for all azahar slots' "$T/xerr" 2>/dev/null && [ $n -lt 600 ]; do sleep 0.05; n=$((n+1)); done
grep -q 'waiting for all azahar slots' "$T/xerr" || fail "case X: exclusive take did not wait (no status line)"
xrt=$(date +%s%N); touch "$T/xrel"
wait $xp || fail "case X: exclusive take failed"
wait
line=$(grep "^took " "$T/xout" || true)
[ -n "$line" ] || fail "case X: no took line"
xslot=$(echo "$line" | awk '{print $2}'); xt=$(echo "$line" | awk '{print $3}')
[ "$xslot" = 1 ] || fail "case X: exclusive take got slot $xslot, want 1"
[ "$xt" -ge "$xrt" ] || fail "case X: exclusive take did not wait for slot 2 (took before the release)"
[ $((xt - xrt)) -le 3000000000 ] || fail "case X: exclusive take came later than 3 s after slot 2 was free ($((xt - xrt)) ns)"
sh "$T/xnorm.sh" > "$T/xnout" 2>/dev/null || fail "case X: normal take after the release failed"
grep -q "^normal 1$" "$T/xnout" || fail "case X: normal take after the release did not get slot 1: $(cat "$T/xnout")"
echo "azslot excl ok"
# TOOLDET6 frozen(): 3 equal h with seq 1, 2, 3 is frozen; 3 equal h with one seq is not.
mkdir -p "$T/fz"
printf 'shot read dma q 0 retry 0 lost 0 draws 1 seq 1 h 53b94dc5\nshot read dma q 0 retry 0 lost 0 draws 1 seq 2 h 53b94dc5\nshot read dma q 0 retry 0 lost 0 draws 1 seq 3 h 53b94dc5\n' > "$T/fz/a.log"
printf 'shot read dma q 0 retry 0 lost 0 draws 1 seq 5 h 53b94dc5\nshot read dma q 0 retry 0 lost 0 draws 1 seq 5 h 53b94dc5\nshot read dma q 0 retry 0 lost 0 draws 1 seq 5 h 53b94dc5\n' > "$T/fz/b.log"
python3 -I - "$ROOT/3ds/tools" "$T/fz/a.log" "$T/fz/b.log" <<'PYF' || fail "frozen(): check failed"
import sys
sys.path.insert(0, sys.argv[1])
import bench
fa = bench.frozen({"log_path": sys.argv[2]})
fb = bench.frozen({"log_path": sys.argv[3]})
assert fa == "frozen: 3 shots h 53b94dc5 seq 1-3", fa
assert fb is None, fb
print("frozen ok")
PYF
echo "azslot test: ok"
