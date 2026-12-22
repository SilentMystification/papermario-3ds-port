#!/bin/sh
# HOSTTIER: fast
# AUDIT: 3ds/tools/pm.d/audit.sh on stub steps (seams AUDIT_CMD_*). Cases: pass; a seeded host fault writes FAIL, the gate_nocache flag and
# exit 0 (a failed audit never blocks); a later pass clears both; the same day skips; --now runs.
# Prints "audit ok".
set -e
A=3ds/tools/pm.d/audit.sh
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
export AUDIT_OUT="$T/out" AUDIT_COMMIT=0123abcd
bad() { echo "FAIL audit: $*"; exit 1; }
AUDIT_DAY=d1 sh $A > "$T/o1.txt" || bad "pass case rc"
grep -qx "audit d1 0123abcd PASS" "$T/out/audit.txt" || bad "pass case: audit.txt $(cat "$T/out/audit.txt")"
[ "$(grep -c . "$T/out/audit.txt")" = 1 ] || bad "pass case: audit.txt is not one line"
[ ! -f "$T/out/gate_nocache" ] || bad "pass case: nocache flag set"
sh $A --nocache && bad "pass case: --nocache said yes"
AUDIT_DAY=d2 AUDIT_CMD_HOST='echo host unit differs; exit 3' sh $A > "$T/o2.txt" || bad "fail case: rc is not 0 (an audit must not block)"
grep -qx "audit d2 0123abcd FAIL host" "$T/out/audit.txt" || bad "fail case: audit.txt $(cat "$T/out/audit.txt")"
grep -q "host unit differs" "$T/out/audit_host.txt" || bad "fail case: step output missing"
sh $A --nocache || bad "fail case: --nocache said no"
sh $A --status | grep -q FAIL || bad "fail case: --status"
AUDIT_DAY=d2 AUDIT_CMD_HOST='exit 5' sh $A > "$T/o3.txt"
grep -q "already ran" "$T/o3.txt" || bad "same day: not skipped"
grep -q "FAIL host" "$T/out/audit.txt" || bad "same day: audit.txt changed"
AUDIT_DAY=d2 AUDIT_CMD_PIPE='exit 1' AUDIT_CMD_KIT='exit 1' sh $A --now > "$T/o4.txt" || bad "--now rc"
grep -qx "audit d2 0123abcd FAIL pipe kit" "$T/out/audit.txt" || bad "--now: two failed steps not named: $(cat "$T/out/audit.txt")"
AUDIT_DAY=d3 sh $A > "$T/o5.txt" || bad "recovery rc"
grep -qx "audit d3 0123abcd PASS" "$T/out/audit.txt" || bad "recovery: no PASS"
[ ! -f "$T/out/gate_nocache" ] || bad "recovery: flag kept"
# COLDWARM (PIPE12): a unit that fails only cold is named in the FAIL line; the same failure warm and cold is no cache fault.
AUDIT_DAY=d4 AUDIT_CMD_WARM='echo ok' AUDIT_CMD_COLD='echo "host.d FAILED: 3ds/tests/host.d/xx.sh (rc 1)"; echo "ND HOST TESTS FAIL"' sh $A > "$T/o6.txt" || bad "cold case rc"
grep -qx "audit d4 0123abcd FAIL cold=3ds/tests/host.d/xx.sh cold=verdict" "$T/out/audit.txt" || bad "cold case: no unit name: $(cat "$T/out/audit.txt")"
AUDIT_DAY=d5 AUDIT_CMD_WARM='echo "host.d FAILED: 3ds/tests/host.d/xx.sh (rc 1)"; echo "ND HOST TESTS FAIL"' AUDIT_CMD_COLD='echo "host.d FAILED: 3ds/tests/host.d/xx.sh (rc 1)"; echo "ND HOST TESTS FAIL"' sh $A --now > "$T/o7.txt" || bad "same-failure case rc"
grep -qx "audit d5 0123abcd PASS" "$T/out/audit.txt" || bad "same failure warm and cold was named: $(cat "$T/out/audit.txt")"
echo "audit ok"
