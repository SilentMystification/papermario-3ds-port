#!/bin/sh
# HOSTTIER: fast
# PIPEGUARD: pipe_budget.py and pipe_layers.py on seeded fixtures in /tmp (no repo file is read): a stage over its budget gives
# OVER and exit 1, within budget exit 0, record appends a line that check reads; a layer list missing a component exits 1,
# a clean list exits 0, a cache without cachecheck exits 1. Prints "pipeguard ok", exit 1 on a failure.
D=/tmp/pipeguard_t; rm -rf $D; mkdir -p $D/ok/3ds/tools $D/ok/3ds/tests $D/miss/3ds/tools $D/cc/3ds/tools $D/cc/3ds/tests
fail() { echo "pipeguard FAIL: $1"; rm -rf $D; exit 1; }
PB="python3 -I 3ds/tools/pipe_budget.py"; PL="python3 -I 3ds/tools/pipe_layers.py"
export PM_PIPE_BUDGET=$D/budget.csv PM_PIPE_TIMES=$D/times.jsonl
printf 'stage,budget_s,reason\nfast_gate_total,180,seed\nbuild,90,seed\n' > $D/budget.csv
printf '{"stage":"build","seconds":50}\n{"stage":"fast_gate_total","seconds":200}\n' > $D/over.jsonl
printf '{"stage":"build","seconds":50}\n{"stage":"fast_gate_total","seconds":120}\n' > $D/within.jsonl

# budget: OVER line and exit 1 for the slow stage; exit 0 within budget
out=$($PB check $D/over.jsonl); rc=$?
[ $rc = 1 ] || fail "over budget: rc $rc, want 1"
echo "$out" | grep -q '^OVER fast_gate_total 200 180$' || fail "over budget: no OVER line: $out"
$PB check $D/within.jsonl >/dev/null; [ $? = 0 ] || fail "within budget: rc not 0"

# record appends a line (stage, seconds, commit, load, cores, cores_waited) that check then reads
$PB record build 240 --file $D/times.jsonl >/dev/null || fail "record failed"
$PB check $D/times.jsonl > $D/rec.out; [ $? = 1 ] || fail "recorded build 240 over 90 not OVER"
grep -q '^OVER build 240 90$' $D/rec.out || fail "recorded line not read: $(cat $D/rec.out)"
grep -q '"cores_waited": 0.0' $D/times.jsonl || fail "record line lacks cores_waited"

# layers: a component (HOSTSEL in a tool) with no line in the list exits 1
printf 'HOSTSEL is named in this fixture tool\n' > $D/miss/3ds/tools/tool.sh
printf 'OTHER | layer | ROW1 | some purpose | NOTEST\n' > $D/miss/list.txt
$PL check --root $D/miss --list $D/miss/list.txt > $D/miss.out; [ $? = 1 ] || fail "missing component: rc not 1"
grep -q '^FAIL HOSTSEL' $D/miss.out || fail "missing component: no FAIL line"

# clean list: the same component with its line and an existing test file that has cachecheck; exit 0
printf 'HOSTSEL is named in this fixture tool\n' > $D/ok/3ds/tools/tool.sh
printf 'echo cachecheck ok\n' > $D/ok/3ds/tests/c.sh
printf '# seed\nHOSTSEL | cache | ROW1 | seeded cache | 3ds/tests/c.sh\n' > $D/ok/list.txt
$PL check --root $D/ok --list $D/ok/list.txt > $D/ok.out; [ $? = 0 ] || fail "clean list: rc not 0: $(cat $D/ok.out)"

# a cache whose test file has no cachecheck exits 1; a test file that does not exist exits 1
printf 'HOSTSEL is named in this fixture tool\n' > $D/cc/3ds/tools/tool.sh
printf 'echo nothing here\n' > $D/cc/3ds/tests/c.sh
printf 'HOSTSEL | cache | ROW1 | seeded cache | 3ds/tests/c.sh\n' > $D/cc/list.txt
$PL check --root $D/cc --list $D/cc/list.txt >/dev/null; [ $? = 1 ] || fail "cache without cachecheck: rc not 1"
printf 'HOSTSEL | layer | ROW1 | seeded | 3ds/tests/none.sh\n' > $D/cc/list2.txt
$PL check --root $D/cc --list $D/cc/list2.txt >/dev/null; [ $? = 1 ] || fail "missing test file: rc not 1"

rm -rf $D
echo "pipeguard ok"
