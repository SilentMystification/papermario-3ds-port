#!/bin/sh
# merge_row.sh <row> [<message-file>]: merge the finished branch <row> into main. Run in the main folder:
#   sh 3ds/tools/merge_row.sh <row> [<message-file>]
# The merge and its gate run in a throwaway worktree of main (build3ds/mg_<row>). main moves (ff-only) only when the gate passes.
# Exit: 0 merged; 2 refused (main dirty or moved, branch missing, not on main); 3 conflict (files printed, main untouched);
# 9 refused: a submodule commit the row sets is in no store; 10 merged, but a kit folder of main is not at its gitlink;
# 11 refused: a gate stage failed (output: build3ds/out/merge_fg_<stage>_<row>.txt; main untouched).
# Gate: build, c0gate (0 0 0), host units; pipeline and kitguard too when tools, tests, kit, build.sh or docker changed.
# PM_FG_BUILD, PM_FG_C0, PM_FG_HOST, PM_FG_TESTS: the four gate commands (tests). WT_GC: a wt_gc.sh replacement (tests).
# Bench files (runs.jsonl, test_budget.csv) are not in git: a merge never touches them (PIPE4 B).
set -u
row=${1:-}; msg=${2:-}
[ -n "$row" ] || { echo "usage: sh 3ds/tools/merge_row.sh <row> [<message-file>]" >&2; exit 2; }
here=$(pwd)
top=$(git rev-parse --show-toplevel 2>/dev/null) || { echo "merge_row: refused: not in a git repo" >&2; exit 2; }
cd "$top" || exit 2
t0=$(date +%s)
tmpd=$(mktemp -d) || exit 2
gwt="$top/build3ds/mg_$row"
out="$top/build3ds/out"; mkdir -p "$out"
cleanup_gwt() { git worktree remove --force "$gwt" >/dev/null 2>&1; rm -rf "$gwt"; git worktree prune >/dev/null 2>&1; }
trap 'cleanup_gwt; rm -rf "$tmpd"' EXIT
if [ -n "$msg" ]; then case "$msg" in /*|[A-Za-z]:*) ;; *) msg="$here/$msg" ;; esac; fi

# 1. refuse
for bf in 3ds/logs/perf/runs.jsonl 3ds/logs/test_budget.csv; do # PIPE4 B: a main still tracking a bench file must have its copy in the store first
    if git ls-files --error-unmatch -- "$bf" >/dev/null 2>&1 && [ ! -e "build3ds/store/$(basename "$bf")" ]; then
        echo "merge_row: refused: build3ds/store/$(basename "$bf") missing; cp $bf there first (the merge deletes the tracked copy)" >&2; exit 2
    fi
done
[ -z "$(git status --porcelain)" ] || { echo "merge_row: refused: main folder has uncommitted or untracked files" >&2; exit 2; }
git rev-parse --verify -q "refs/heads/$row" >/dev/null || { echo "merge_row: refused: branch $row does not exist" >&2; exit 2; }
[ "$(git symbolic-ref --short -q HEAD || true)" = main ] || { echo "merge_row: refused: not on main" >&2; exit 2; }
pre=$(git rev-parse HEAD)
if [ -z "$msg" ]; then
    msg="$tmpd/msg"; printf 'Merge %s (ws_%s): %s\n' "$row" "$row" "$(git log -1 --format=%s "refs/heads/$row" | cut -c1-200)" > "$msg"
fi

# 2. KITGUARD: each submodule gitlink the row sets must be a commit of main's module store. The row worktree holds it
# (its module store goes away with the worktree): fetch it into main's store as branch row-<row>. Exit 9 while it is missing.
base=$(git merge-base main "$row") || base=
git diff --raw --no-abbrev "$base" "$row" | awk -F'\t' '{ split($1, a, " "); if (a[2] == "160000" && a[4] !~ /^0+$/) print a[4] "\t" $2 }' > "$tmpd/subs"
while IFS='	' read -r sha spath; do
    [ -n "$sha" ] || continue
    [ -e "$top/$spath/.git" ] || { echo "merge_row: refused: submodule $spath is not checked out in main (cannot hold $sha)" >&2; exit 9; }
    if ! git -C "$top/$spath" cat-file -e "$sha^{commit}" 2>/dev/null; then
        wgd=$(git -C "$top/build3ds/wt/$row/$spath" rev-parse --absolute-git-dir 2>/dev/null) || wgd=
        if [ -z "$wgd" ] || ! git -C "$wgd" cat-file -e "$sha^{commit}" 2>/dev/null; then
            echo "merge_row: refused: submodule $spath commit $sha is not in the row worktree or main" >&2; exit 9
        fi
        git -C "$wgd" branch -f "row-$row" "$sha" >/dev/null 2>&1 || true
        git -C "$top/$spath" fetch -q "$wgd" "+refs/heads/row-$row:refs/heads/row-$row" >/dev/null 2>&1 || true
        git -C "$top/$spath" cat-file -e "$sha^{commit}" 2>/dev/null || {
            echo "merge_row: refused: submodule $spath commit $sha is not in main's module store after fetch" >&2; exit 9; }
    fi
done < "$tmpd/subs"

# 3. merge in the throwaway worktree of main
cleanup_gwt; git worktree add -q --detach "$gwt" "$pre" || { echo "merge_row: refused: worktree of main failed" >&2; exit 2; }
cd "$gwt" || exit 2
if ! git merge --no-ff -q -F "$msg" "$row" > "$tmpd/merge" 2>&1; then
    echo "merge_row: conflicts in:" >&2; git diff --name-only --diff-filter=U | sed 's/^/  /' >&2
    exit 3
fi
mt=$(date +%s)
git -c protocol.file.allow=always submodule update -q >/dev/null 2>&1 || true

# 4. gate on the merged tree. Scope: pipeline and kitguard only when a tool, a test, the kit, build.sh or docker changed.
gate() { # <stage> <command>
    s=$(date +%s)
    PM_ROW=merge PM_LANE=merge sh -c "$2" > "$out/merge_fg_$1_$row.txt" 2>&1 || {
        echo "merge_row: refused: gate $1 failed (output $out/merge_fg_$1_$row.txt); main unchanged" >&2; exit 11; }
    eval "g_$1=$(( $(date +%s) - s ))"
}
gate build "${PM_FG_BUILD:-sh 3ds/build.sh}"
s=$(date +%s)
sh -c "${PM_FG_C0:-python3 3ds/tools/c0gate.py build3ds/lane-merge/pm_3ds.elf}" > "$out/merge_fg_c0_$row.txt" 2>&1
case "$(tail -n 1 "$out/merge_fg_c0_$row.txt")" in "c0gate calls 0 interp 0 state 0") ;; *)
    echo "merge_row: refused: gate c0gate failed (output $out/merge_fg_c0_$row.txt); main unchanged" >&2; exit 11 ;; esac
g_c0=$(( $(date +%s) - s ))
gate host "${PM_FG_HOST:-sh 3ds/tools/nd_host_test.sh}"
g_tests=0; scope=src
git diff --name-only "$pre" HEAD | grep -Eq '^(3ds/tools/|3ds/tests/|libs/ctr-devkit|3ds/build\.sh|docker/)' && scope=tools
if [ "$scope" = tools ]; then gate tests "${PM_FG_TESTS:-sh 3ds/tests/pipeline/run.sh all && sh 3ds/tests/kitguard/run.sh}"; fi

# 5. land: main moves to the merged tree, only when main is still where the gate started
cd "$top" || exit 2
[ "$(git rev-parse HEAD)" = "$pre" ] || { echo "merge_row: refused: main moved during the gate; nothing landed" >&2; exit 2; }
git merge --ff-only -q "$(git -C "$gwt" rev-parse HEAD)" > "$tmpd/ff" 2>&1 || { cat "$tmpd/ff" >&2; echo "merge_row: refused: main cannot fast-forward (main folder changed)" >&2; exit 2; }

# 6. KITGUARD/PIPETEST: each kit folder of main is at its gitlink (git merge does not move a submodule checkout). Exit 10.
kitrc=0
while IFS='	' read -r ksha kpath; do
    [ -n "$ksha" ] || continue
    if ! git -C "$top" -c protocol.file.allow=always submodule update -q -- "$kpath" >/dev/null 2>&1 || [ "$(git -C "$top/$kpath" rev-parse HEAD 2>/dev/null)" != "$ksha" ]; then
        echo "merge_row: kit $kpath of main is not at its gitlink $ksha after the merge" >&2; kitrc=10
    fi
done < "$tmpd/subs"

# 7. remove the row worktree (wt_gc) and the branch (-d: only when merged)
if [ -n "${WT_GC:-}" ]; then sh "$WT_GC" --apply --only "$row"; else sh 3ds/tools/wt_gc.sh --apply --only "$row"; fi
gcrc=$?
if git branch -d "$row" >/dev/null 2>&1; then bstate=deleted; else bstate=kept; fi

# 8. summary (seconds per stage)
echo "merge_row: merged $row as $(git rev-parse --short HEAD) in $(( $(date +%s) - t0 )) s: merge $(( mt - t0 )) s, build $g_build s, c0gate $g_c0 s, host $g_host s, tests $g_tests s"
echo "merge_row: wt_gc rc $gcrc; branch $row $bstate"
[ "$kitrc" -eq 0 ] || exit 10
exit 0
