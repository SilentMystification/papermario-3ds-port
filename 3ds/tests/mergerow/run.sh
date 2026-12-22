#!/bin/sh
# Host test for 3ds/tools/merge_row.sh: twelve cases in temp git repos. Run from the repo root:
#   sh 3ds/tests/mergerow/run.sh
# Prints "mergerow: N/12 PASS"; exit 0 only when all pass. wt_gc is a stub (WT_GC). The merge gate runs stubs.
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
    printf 'build3ds/\n' > .gitignore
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

# (f) PIPE4 B: the bench store of a worktree is the one build3ds/store of the main folder; a merge leaves it alone
mk f; git worktree add -q build3ds/wt/X -b X main
mkdir -p build3ds/store; printf '{"run_id":1}\n' > build3ds/store/runs.jsonl
got=$(cd build3ds/wt/X && sh "$ROOT/3ds/tools/store_path.sh" runs.jsonl)
want="$(cd "$T/rf/build3ds/store" && pwd -P)/runs.jsonl"
( cd build3ds/wt/X && echo g > g.txt && git add g.txt && git commit -q -m "X: g" )
rc=$(run)
p=no
if [ "$rc" = 0 ] && [ "$(cd "$(dirname "$got")" && pwd -P)/runs.jsonl" = "$want" ] && [ "$(cat build3ds/store/runs.jsonl)" = '{"run_id":1}' ] \
   && [ -z "$(git ls-files -- 3ds/logs/perf/runs.jsonl build3ds/store)" ] && [ ! -d build3ds/wt/X ]; then p=yes; fi
result $p "(f) store path of a worktree is the main store; merge leaves it alone rc=$rc"

# (g) PIPE4 B: the bench files are not in git: a merge never conflicts on them (store and tracked copy)
mk g; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main; echo m > main.txt; git add main.txt; git commit -q -m "main: m"
rc=$(run)
p=no
if [ "$rc" = 0 ] && [ -f g.txt ] && [ -z "$(git ls-files -u)" ]; then p=yes; fi
result $p "(g) bench files untracked: merge with main rc=$rc"

# (k) PIPE4 B: main still tracks runs.jsonl and the store has no copy: refused (exit 2), main unchanged
mk k; mkdir -p 3ds/logs/perf; printf "{\"run_id\":1}\n" > 3ds/logs/perf/runs.jsonl; git add -f 3ds/logs/perf/runs.jsonl; git commit -q -m "track bench file"; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main; before=$(git rev-parse HEAD)
rc=$(run)
p=no
if [ "$rc" = 2 ] && [ "$(git rev-parse HEAD)" = "$before" ] && grep -q "build3ds/store/runs.jsonl missing" "$OUT"; then p=yes; fi
result $p "(k) tracked bench file without a store copy: refused rc=$rc"

# (l) PIPE4 fault: an active submodule that main does not check out (its URL hangs: ssh stub sleeps 60 s) must not be
# cloned by the gate: the merge finishes in under 30 s, rc 0. A plain `submodule update` in the gate tree hung 15 min.
mk l; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main
fake=$(git rev-parse HEAD); git update-index --add --cacheinfo "160000,$fake,reference/slow"
printf '[submodule "reference/slow"]\n\tpath = reference/slow\n\turl = ssh://nohost.invalid/slow.git\n' > .gitmodules
mkdir -p reference/slow; git add .gitmodules && git commit -q -m "main: slow submodule entry" && git config submodule.reference/slow.url ssh://nohost.invalid/slow.git && git config submodule.reference/slow.active true
t0=$(date +%s); GIT_SSH_COMMAND="sleep 60" sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?; t1=$(date +%s)
p=no
if [ "$rc" = 0 ] && [ $((t1 - t0)) -lt 30 ] && [ -f g.txt ]; then p=yes; fi
result $p "(l) an unchecked-out active submodule is not cloned by the gate: rc=$rc in $((t1 - t0)) s"

# (i) no post-merge queue and no wait: the merge takes under 5 s with stubs
mk i; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main
t0=$(date +%s); sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?; t1=$(date +%s)
p=no
if [ "$rc" = 0 ] && [ $((t1 - t0)) -lt 5 ] && ! grep -q "post_merge" "$OUT"; then p=yes; fi
result $p "(i) no post-merge queue: merge_row took $((t1 - t0)) s rc=$rc"

# (m) PIPE10: the build and the host gate run in parallel. Each stub waits (cap 10 s) for the other to start; the build
# stub writes $T/overlap only when the host stub started while the build still ran. Sequential stages: no overlap file.
cat > "$T/bstub.sh" <<'STUB'
#!/bin/sh
touch "$HS_T/b_started"; n=0
while [ ! -f "$HS_T/h_started" ] && [ "$n" -lt 100 ]; do sleep 0.1; n=$((n + 1)); done
[ -f "$HS_T/h_started" ] && touch "$HS_T/overlap"
exit 0
STUB
cat > "$T/hstub.sh" <<'STUB'
#!/bin/sh
n=0; while [ ! -f "$HS_T/b_started" ] && [ "$n" -lt 100 ]; do sleep 0.1; n=$((n + 1)); done
touch "$HS_T/h_started"; exit 0
STUB
export HS_T="$T"
mk m; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main; echo m > main.txt; git add main.txt; git commit -q -m "main: m"
PM_FG_BUILD="sh $T/bstub.sh" PM_FG_HOST="sh $T/hstub.sh" sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc" = 0 ] && [ -f "$T/overlap" ] && [ -f g.txt ]; then p=yes; fi
result $p "(m) build and host gate stages overlap: rc=$rc"
rm -f "$T/b_started" "$T/h_started" "$T/overlap"

# (n) PIPE10 seeded fault: the build fails while the host stage runs in parallel: exit 11, the build is named, main unchanged
mk n; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main; echo m > main.txt; git add main.txt; git commit -q -m "main: m"
before=$(git rev-parse HEAD)
PM_FG_BUILD=false sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc" = 11 ] && [ "$(git rev-parse HEAD)" = "$before" ] && grep -q "gate build failed" "$OUT"; then p=yes; fi
result $p "(n) failing build with parallel host: exit 11, main unchanged rc=$rc"

# (o) PIPE10 conflict pre-check: a conflict is found before the gate starts: the pre-check message names the file, exit 3,
# no gate stage ran (the build stub writes $T/built only when it runs). Seeded fault: without the pre-check the message is missing.
mk o; git checkout -q -b X; echo branch > f.txt; git commit -q -am "X: f"
git checkout -q main; echo main > f.txt; git commit -q -am "main: f"
before=$(git rev-parse HEAD)
PM_FG_BUILD="touch $T/built" sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc" = 3 ] && [ ! -f "$T/built" ] && [ "$(git rev-parse HEAD)" = "$before" ] && grep -q "conflict pre-check" "$OUT" && grep -q "^  f.txt" "$OUT"; then p=yes; fi
result $p "(o) conflict pre-check: exit 3 before the gate, file named, no gate stage rc=$rc"
rm -f "$T/built"

# PIPE10: main moves during the gate. The build stub commits to main (MVD main folder, MVF file) while the gate runs.
cat > "$T/mvmain.sh" <<'STUB'
#!/bin/sh
cd "$MVD" && mkdir -p "$(dirname "$MVF")" && echo moved >> "$MVF" && git add -- "$MVF" && git commit -q -m "main: move $MVF"
STUB
C0LINE='echo x >> '"$T"'/c0_runs; echo c0gate calls 0 interp 0 state 0'

# (p) new main commits touch only docs/handoff: the row lands on the new main, no re-gate (c0gate runs once)
mk p; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main; rm -f "$T/c0_runs"
MVD="$T/rp" MVF=docs/handoff/note_p.md PM_FG_BUILD="sh $T/mvmain.sh" PM_FG_C0="$C0LINE" sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc" = 0 ] && [ -f g.txt ] && [ -f docs/handoff/note_p.md ] && [ "$(wc -l < "$T/c0_runs")" = 1 ] \
   && [ -z "$(git rev-parse --verify -q refs/heads/X)" ]; then p=yes; fi
result $p "(p) main moved by docs/handoff only: row lands, no re-gate rc=$rc"

# (q) new main commits touch code the row does not change: the row lands, c0gate re-runs (twice in all)
mk q; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main; rm -f "$T/c0_runs"
MVD="$T/rq" MVF=m.txt PM_FG_BUILD="sh $T/mvmain.sh" PM_FG_C0="$C0LINE" sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc" = 0 ] && [ -f g.txt ] && [ -f m.txt ] && [ "$(wc -l < "$T/c0_runs")" = 2 ]; then p=yes; fi
result $p "(q) main moved by a disjoint file: row lands after a c0gate re-run rc=$rc"

# (r) seeded fault: new main commits touch a file the row changes: refused (exit 2), nothing landed, branch kept
mk r; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"
git checkout -q main
MVD="$T/rr" MVF=g.txt PM_FG_BUILD="sh $T/mvmain.sh" sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc" = 2 ] && grep -q "change files the row changes" "$OUT" && [ "$(cat g.txt)" = moved ] && [ -n "$(git rev-parse --verify -q refs/heads/X)" ]; then p=yes; fi
result $p "(r) main moved onto a file the row changes: refused exit 2, branch kept rc=$rc"

# PIPE10 memcheck: the gated build prints its margin (stub: MM KB, verdict VERD). A margin below the parent's margin
# (the margin of the main the gate started from, recorded when a row lands) is refused. A standing OVER is not a failure.
cat > "$T/memstub.sh" <<'STUB'
#!/bin/sh
mkdir -p build3ds/lane-merge && echo "memcheck: static 1 margin $MM device o3ds_xl ${VERD:-OK}" > build3ds/lane-merge/memcheck_line.txt
STUB
mk s; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"; git checkout -q main
MM=300 PM_FG_BUILD="sh $T/memstub.sh" sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc1=$?
git checkout -q -b Y; echo h > h.txt; git add h.txt; git commit -q -m "Y: h"; git checkout -q main
before=$(git rev-parse HEAD)
MM=200 PM_FG_BUILD="sh $T/memstub.sh" sh "$SCRIPT" Y "$MSG" > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc1" = 0 ] && [ "$rc" = 11 ] && grep -q "gate memcheck" "$OUT" && [ "$(git rev-parse HEAD)" = "$before" ]; then p=yes; fi
result $p "(s) margin 200 below the parent margin 300: refused exit 11 rc=$rc (first rc=$rc1)"

# (t) a standing OVER (margin below the safety) with no regression: both merges pass
mk t; git checkout -q -b X; echo g > g.txt; git add g.txt; git commit -q -m "X: g"; git checkout -q main
MM=100 VERD=OVER PM_FG_BUILD="sh $T/memstub.sh" sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc1=$?
git checkout -q -b Y; echo h > h.txt; git add h.txt; git commit -q -m "Y: h"; git checkout -q main
MM=100 VERD=OVER PM_FG_BUILD="sh $T/memstub.sh" sh "$SCRIPT" Y "$MSG" > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc1" = 0 ] && [ "$rc" = 0 ]; then p=yes; fi
result $p "(t) standing OVER, no regression: both merge rc=$rc1 $rc"

if [ "$pass" = "$n" ]; then echo "mergerow: $pass/$n PASS"; exit 0; fi
echo "mergerow: $pass/$n PASS"; exit 1
