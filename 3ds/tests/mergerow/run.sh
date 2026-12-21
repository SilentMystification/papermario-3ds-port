#!/bin/sh
# Host test for 3ds/tools/merge_row.sh: ten cases in temp git repos. Run from the repo root:
#   sh 3ds/tests/mergerow/run.sh
# Prints "mergerow: N/10 PASS"; exit 0 only when all pass. wt_gc is a stub (WT_GC). The merge gate runs stubs.
set -u
ROOT=$(git rev-parse --show-toplevel) || exit 2
SCRIPT="$ROOT/3ds/tools/merge_row.sh"
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
MSG="$T/msg.txt"; echo "merge X" > "$MSG"
OUT="$T/out.txt"

cat > "$T/wt_gc_stub.sh" <<'STUB'
#!/bin/sh
# stub for wt_gc.sh --apply --only <row>: removes the row worktree only
echo "wt_gc stub: $*"
row=$3
if [ -d "build3ds/wt/$row" ]; then git worktree remove --force "build3ds/wt/$row"; fi
exit 0
STUB
export WT_GC="$T/wt_gc_stub.sh"
export PM_FG_BUILD="true" PM_FG_C0="echo c0gate calls 0 interp 0 state 0" PM_FG_HOST="true" PM_FG_TESTS="true" # gate stubs

mk() {
    d="$T/r$1"; mkdir -p "$d"; cd "$d" || exit 2
    git init -q -b main && git config user.email t@t && git config user.name t && git config core.autocrlf false
    mkdir -p docs/handoff 3ds/logs/perf
    echo "row X" > docs/handoff/row_X.md
    echo base > f.txt
    printf '{"run_id":1}\n' > 3ds/logs/perf/runs.jsonl
    printf 'build3ds/\n' > .gitignore
    mkdir -p 3ds/tools; printf '#!/bin/sh\nexit 0\n' > 3ds/tools/wt_sync.sh  # WTSYNC stub (merge_row step 1 calls it on main)
    git add -A && git commit -q -m base
}
run() { sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; r=$?; echo $r; }
pass=0; n=0
result() {
    n=$((n+1))
    if [ "$1" = yes ]; then pass=$((pass+1)); echo "  PASS $2"; else echo "  FAIL $2"; sed 's/^/      /' "$OUT"; fi
}

# (a) clean branch: merged, branch deleted, merge commit
mk a; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main; echo m > main.txt; git add main.txt; git commit -q -m "main: m"
rc=$(run)
p=no
if [ "$rc" = 0 ] && [ -f g.txt ] && [ -z "$(git rev-parse --verify -q refs/heads/X)" ] \
   && [ "$(git cat-file -p HEAD | grep -c '^parent')" = 2 ] && grep -q "merged X as" "$OUT"; then p=yes; fi
result $p "(a) clean branch merged, branch deleted rc=$rc"

# (b) branch deleted the row file, main edited it: a conflict (exit 3), main unchanged, the file is named
mk b; git checkout -q -b X; git rm -q docs/handoff/row_X.md; echo g > g.txt; git add g.txt; git commit -q -m "X: g, drop row file"
git checkout -q main; echo edited > docs/handoff/row_X.md; git commit -q -am "main: edit row file"
before=$(git rev-parse HEAD)
rc=$(run)
p=no
if [ "$rc" = 3 ] && [ "$(git rev-parse HEAD)" = "$before" ] && grep -q "docs/handoff/row_X.md" "$OUT"; then p=yes; fi
result $p "(b) row file deleted on branch, edited on main: exit 3, main unchanged rc=$rc"

# (c) real conflict in f.txt: exit 3, main unchanged, the file is printed
mk c; git checkout -q -b X; echo branch > f.txt; git commit -q -am "X: f"
git checkout -q main; echo main > f.txt; git commit -q -am "main: f"
before=$(git rev-parse HEAD)
rc=$(run)
p=no
if [ "$rc" = 3 ] && [ "$(git rev-parse HEAD)" = "$before" ] && [ -z "$(git status --porcelain)" ] && grep -q "^  f.txt" "$OUT"; then p=yes; fi
result $p "(c) real conflict: exit 3, main unchanged rc=$rc"

# (d) seeded broken change: the host gate fails (exit 11), main byte-unchanged, branch kept
mk d; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main; echo m > main.txt; git add main.txt; git commit -q -m "main: m"
before=$(git rev-parse HEAD)
PM_FG_HOST=false sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc" = 11 ] && [ "$(git rev-parse HEAD)" = "$before" ] && [ -z "$(git status --porcelain)" ] && [ ! -f g.txt ] \
   && [ -n "$(git rev-parse --verify -q refs/heads/X)" ]; then p=yes; fi
result $p "(d) failing gate: exit 11, main unchanged rc=$rc"

# (e) dirty main: exit 2
mk e; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main; echo dirty > dirty.txt
before=$(git rev-parse HEAD)
rc=$(run)
p=no
if [ "$rc" = 2 ] && [ "$(git rev-parse HEAD)" = "$before" ]; then p=yes; fi
result $p "(e) dirty main: exit 2 rc=$rc"

# (f) runs.jsonl: worktree copy has run_id 1 (known), 2 and 3 (new); 2 appended, 1 skipped
mk f; git worktree add -q build3ds/wt/X -b X main
( cd build3ds/wt/X && echo g > g.txt && git add g.txt && git commit -q -m "X: g" \
  && printf '{"run_id":1}\n{"run_id":2}\n{"run_id":3}\n' > 3ds/logs/perf/runs.jsonl )
rc=$(run)
p=no
if [ "$rc" = 0 ] && [ "$(wc -l < 3ds/logs/perf/runs.jsonl | tr -d ' ')" = 3 ] \
   && git log -2 --format=%s | grep -qx "runs.jsonl: X runs" \
   && grep -q "runs lines added 2, known skipped 1" "$OUT" \
   && [ ! -d build3ds/wt/X ]; then p=yes; fi
result $p "(f) runs.jsonl: 2 appended, 1 known skipped rc=$rc"

# (g) branch and main both edit runs.jsonl: merged, main's version kept, no unmerged file left
mk g; git checkout -q -b X; echo g > g.txt; printf '{"run_id":1}\n{"run_id":5,"branch":1}\n' > 3ds/logs/perf/runs.jsonl
git add g.txt 3ds/logs/perf/runs.jsonl; git commit -q -m "X: g, runs"
git checkout -q main; printf '{"run_id":1}\n{"run_id":4,"main":1}\n' > 3ds/logs/perf/runs.jsonl
git commit -q -am "main: runs"
rc=$(run)
p=no
if [ "$rc" = 0 ] && [ "$(cat 3ds/logs/perf/runs.jsonl)" = "$(printf '{"run_id":1}\n{"run_id":4,"main":1}')" ] \
   && [ -f g.txt ] && [ -z "$(git ls-files -u)" ] && [ -z "$(git rev-parse --verify -q refs/heads/X)" ]; then p=yes; fi
result $p "(g) runs.jsonl edited on branch and main: merged, main's version kept rc=$rc"

# (h) a post-merge FAIL file in main does not refuse a merge: merged, rc 0
mk h; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main; mkdir -p build3ds/out; printf 'commit 0123\nstep 3\n' > build3ds/out/postmerge_FAIL.txt
rc=$(run)
p=no
if [ "$rc" = 0 ] && [ -f g.txt ] && [ -z "$(git rev-parse --verify -q refs/heads/X)" ]; then p=yes; fi
result $p "(h) post-merge FAIL file does not refuse a merge rc=$rc"

# (i) no post-merge queue and no wait: the merge takes under 5 s with stubs
mk i; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main
t0=$(date +%s); sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?; t1=$(date +%s)
p=no
if [ "$rc" = 0 ] && [ $((t1 - t0)) -lt 5 ] && ! grep -q "post_merge" "$OUT"; then p=yes; fi
result $p "(i) no post-merge queue: merge_row took $((t1 - t0)) s rc=$rc"

# (j) two merges in a row, a FAIL file between them: both land
mk j; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q -b Y main; echo y > y.txt; git add y.txt; git commit -q -m "Y: y"; git checkout -q main
sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?
mkdir -p build3ds/out; printf 'commit 0123\nstep 3\n' > build3ds/out/postmerge_FAIL.txt
sh "$SCRIPT" Y "$MSG" > "$T/out2.txt" 2>&1; rc2=$?
p=no
if [ "$rc" = 0 ] && [ "$rc2" = 0 ] && [ -f g.txt ] && [ -f y.txt ]; then p=yes; fi
result $p "(j) merge after a FAIL file lands rc=$rc rc2=$rc2"

if [ "$pass" = "$n" ]; then echo "mergerow: $pass/$n PASS"; exit 0; fi
echo "mergerow: $pass/$n PASS"; exit 1
