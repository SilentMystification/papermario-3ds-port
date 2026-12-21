#!/bin/sh
# AUDIT: 3ds/tools/pm.d/audit.sh on stub steps (seams AUDIT_CMD_*). Cases: pass; a seeded cold mismatch reports FAIL, writes the
# report and the nocache flag, and exits 0 (a failed audit never blocks); a later pass clears both; the same day skips; --now runs.
# Prints "audit ok".
set -e
A=3ds/tools/pm.d/audit.sh
T=/tmp/audit_t$$
rm -rf "$T"; mkdir -p "$T"
export AUDIT_OUT="$T/out" AUDIT_COMMIT=0123abcd
bad() { echo "FAIL audit: $*"; exit 1; }
AUDIT_DAY=d1 sh $A > "$T/o1.txt" || bad "pass case rc"
grep -q '"result":"PASS"' "$T/out/audit.json" || bad "pass case: no PASS in audit.json"
[ ! -f "$T/out/gate_nocache" ] || bad "pass case: nocache flag set"
sh $A --nocache && bad "pass case: --nocache said yes"
AUDIT_DAY=d2 AUDIT_CMD_COLD='echo cold build differs; exit 3' sh $A > "$T/o2.txt" || bad "fail case: rc is not 0 (an audit must not block)"
grep -q '"result":"FAIL","failed":"cold"' "$T/out/audit.json" || bad "fail case: audit.json $(cat "$T/out/audit.json")"
grep -q "cold build differs" "$T/out/audit_FAIL.txt" || bad "fail case: report has no step output"
sh $A --nocache || bad "fail case: --nocache said no"
sh $A --status | grep -q FAIL || bad "fail case: --status"
AUDIT_DAY=d2 AUDIT_CMD_COLD='exit 5' sh $A > "$T/o3.txt"
grep -q "already ran" "$T/o3.txt" || bad "same day: not skipped"
grep -q '"result":"FAIL"' "$T/out/audit.json" || bad "same day: audit.json changed"
AUDIT_DAY=d2 AUDIT_CMD_TEST='exit 1' AUDIT_CMD_GEN='exit 1' sh $A --now > "$T/o4.txt" || bad "--now rc"
grep -q '"failed":"test gen"' "$T/out/audit.json" || bad "--now: two failed steps not named: $(cat "$T/out/audit.json")"
AUDIT_DAY=d3 sh $A > "$T/o5.txt" || bad "recovery rc"
grep -q '"result":"PASS"' "$T/out/audit.json" || bad "recovery: no PASS"
[ ! -f "$T/out/audit_FAIL.txt" ] && [ ! -f "$T/out/gate_nocache" ] || bad "recovery: report or flag kept"
rm -rf "$T"
echo "audit ok"
