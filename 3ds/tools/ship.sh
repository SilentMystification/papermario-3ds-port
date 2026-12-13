#!/bin/sh
# ship.sh <ip> <row>...: the one command for "merge and deploy". The orchestrator runs it as one background job, no merger agent.
#   sh 3ds/tools/ship.sh 192.168.8.221 ROW1 ROW2 ...   (no rows: build and push main as it is)
# Steps: merge_row.sh for each row (exit 6 = branch kept because of tool output in its worktree: drop the two tool files there
# with git checkout and run merge_row.sh once more; any other non-zero exit stops the script), then build, binchk, push (devlink).
# Output: build3ds/out/ship_merge.txt, ship_build.txt, ship_binchk.txt, ship_push.txt. The last line of ship_push.txt is SHIP_DONE.
# Run it in the main folder, main clean. No other build may run during the push.
set -eu
ip=${1:-}
if [ -z "$ip" ]; then echo "usage: sh 3ds/tools/ship.sh <ip> [<row>...]" >&2; exit 2; fi
shift
out=build3ds/out
mkdir -p "$out"
: > "$out/ship_merge.txt"
rm -f "$out/ship_push.txt" "$out/ship_binchk.txt" "$out/ship_build.txt"
for row in "$@"; do
    rc=0
    sh 3ds/tools/merge_row.sh "$row" >> "$out/ship_merge.txt" 2>&1 || rc=$?
    if [ "$rc" = 6 ] && [ -d "build3ds/wt/$row" ]; then
        git -C "build3ds/wt/$row" checkout -- 3ds/logs/perf/runs.jsonl 3ds/logs/test_budget.csv >> "$out/ship_merge.txt" 2>&1 || true
        rc=0
        sh 3ds/tools/merge_row.sh "$row" >> "$out/ship_merge.txt" 2>&1 || rc=$?
    fi
    if [ "$rc" != 0 ]; then
        echo "SHIP_STOP: merge_row.sh $row exit $rc" >> "$out/ship_merge.txt"
        echo "SHIP_STOP: merge_row.sh $row exit $rc (see $out/ship_merge.txt)" >&2
        exit "$rc"
    fi
done
sh 3ds/build.sh > "$out/ship_build.txt" 2>&1
python3 3ds/tools/binchk.py build3ds/pm_3ds.elf --file docs/handoff/push_strings.txt > "$out/ship_binchk.txt" 2>&1
grep -q "binchk OK" "$out/ship_binchk.txt"
python3 3ds/tools/devlink.py "$ip" push build3ds/pm_3ds.cia > "$out/ship_push.txt" 2>&1
echo SHIP_DONE >> "$out/ship_push.txt"
