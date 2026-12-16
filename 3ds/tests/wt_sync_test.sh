#!/bin/sh
# WTSYNC: run by hand (sh 3ds/tests/wt_sync_test.sh): the host.d image has no git. wt_sync.sh in a temp repo: a dirty bench-tool file is committed as written (--files) and does not block a merge of main.
# Prints "wt_sync ok", exit 1 on a failure.
ROOT=$(pwd)
T=$(mktemp -d /tmp/wtsync.XXXXXX) || exit 1
O=$(mktemp -d /tmp/wtsyncout.XXXXXX) || { rm -rf "$T"; exit 1; }
fail() { echo "wt_sync FAIL $1"; cat "$O"/*.out 2>/dev/null | head -20; rm -rf "$T" "$O"; exit 1; }
cd "$T" || fail cd
git init -q . || fail init
git symbolic-ref HEAD refs/heads/main
git config user.email t@t.invalid
git config user.name wtsync
mkdir -p 3ds/logs/perf 3ds/tools
printf 'budget 1\n' > 3ds/logs/test_budget.csv
printf '{"run_id":"a"}\n' > 3ds/logs/perf/runs.jsonl
cp "$ROOT/3ds/tools/wt_sync.sh" 3ds/tools/wt_sync.sh
git add -A && git commit -q -m init || fail init-commit
git checkout -q -b r1 || fail branch
printf 'row\n' > x.txt
git add x.txt && git commit -q -m "row x" || fail row-commit
git checkout -q main || fail checkout-main
# the tool writes runs.jsonl in main, then main gets a new commit
printf '{"run_id":"b"}\n' >> 3ds/logs/perf/runs.jsonl
sh 3ds/tools/wt_sync.sh --files > "$O/f1.out" 2>&1 || fail files-rc
[ -z "$(git status --porcelain)" ] || fail files-dirty
git log -1 --format=%s | grep -q "^bench tool files: commit as written" || fail files-msg
printf 'main\n' > y.txt
git add y.txt && git commit -q -m "main y" || fail main-commit
# the row worktree has the tool file dirty: wt_sync commits it, then merges main
git checkout -q r1 || fail checkout-r1
printf 'budget 3\n' >> 3ds/logs/test_budget.csv
sh 3ds/tools/wt_sync.sh main > "$O/m1.out" 2>&1 || fail merge-rc
[ -z "$(git status --porcelain)" ] || fail merge-dirty
[ -f y.txt ] || fail merge-no-main
grep -q "budget 3" 3ds/logs/test_budget.csv || fail merge-content
# a clean tree with nothing to commit still merges
git checkout -q main || fail checkout-main2
printf 'z\n' > z.txt && git add z.txt && git commit -q -m "main z" || fail z-commit
git checkout -q r1 || fail checkout-r1b
sh 3ds/tools/wt_sync.sh main > "$O/m2.out" 2>&1 || fail clean-merge-rc
[ -f z.txt ] || fail clean-merge-no-z
rm -rf "$T" "$O"
echo "wt_sync ok"
exit 0
