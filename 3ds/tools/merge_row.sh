#!/bin/sh
# merge_row.sh <row> [<message-file>]: merge the finished branch <row> into main. Run in the main folder:
#   sh 3ds/tools/merge_row.sh <row> [<message-file>]
# The merge and its gate run in a throwaway worktree of main (build3ds/mg_<row>). main moves (ff-only) only when the gate passes.
# Exit: 0 merged; 2 refused (main dirty or moved, branch missing, not on main); 3 conflict (files printed, main untouched);
# 9 refused: a submodule commit the row sets is in no store; 10 merged, but a kit folder of main is not at its gitlink;
# 11 refused: a gate stage failed (output: build3ds/out/merge_fg_<stage>_<row>.txt; main untouched).
# Gate: build, c0gate (0 0 0), host units; pipeline and kitguard too when tools, tests, kit, build.sh or docker changed.
# PM_FG_BUILD, PM_FG_C0, PM_FG_HOST, PM_FG_TESTS: the four gate commands (tests). WT_GC: a wt_gc.sh replacement (tests).
# Run lines of the row worktree copy (3ds/logs/perf/runs.jsonl) are appended in the gate tree: commit "runs.jsonl: <row> runs".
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
if [ "$(git symbolic-ref --short -q HEAD || true)" = main ]; then # WTSYNC (stage B removes it): the bench-tool files are committed first
    sh 3ds/tools/wt_sync.sh --files || { echo "merge_row: refused: the bench-tool files could not be committed" >&2; exit 2; }
fi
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
    if [ ! -e "$top/$spath/.git" ]; then
        echo "merge_row: refused: submodule $spath is not checked out in main (cannot hold $sha)" >&2; exit 9
    fi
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
runs=3ds/logs/perf/runs.jsonl
if ! git merge --no-ff -q -F "$msg" "$row" > "$tmpd/merge" 2>&1; then
    unm=$(git diff --name-only --diff-filter=U)
    other=$(printf '%s\n' "$unm" | grep -vx -e "$runs" -e '' || true)
    if [ -z "$unm" ] || [ -n "$other" ]; then
        echo "merge_row: conflicts in:" >&2; printf '%s\n' "$unm" | grep -v '^$' | sed 's/^/  /' >&2
        exit 3
    fi
    # runs.jsonl: main's version (step 4 appends the row lines)
    git checkout -q --ours -- "$runs" && git add -f -- "$runs" && git commit -q --no-edit || {
        cat "$tmpd/merge" >&2; echo "merge_row: merge of $row failed" >&2; exit 3; }
fi
mt=$(date +%s)

# 4. runs.jsonl: lines of the row worktree copy whose run_id the merged tree does not have, appended in file order
wrun="$top/build3ds/wt/$row/$runs"; mrun="$gwt/$runs"
added=0; skipped=0
if [ -f "$wrun" ] && [ -s "$wrun" ]; then
    awk -v sk="$tmpd/skip" '
        function rid(s,  v) {
            if (match(s, /"run_id":[^,}]*/)) { v = substr(s, RSTART + 9, RLENGTH - 9); gsub(/\r/, "", v); return v }
            return ""
        }
        FNR == NR { r = rid($0); if (r != "") known[r] = 1; else seen[$0] = 1; next }
        $0 == "" || $0 == "\r" { next }
        { r = rid($0)
          if (r == "") { if (!($0 in seen)) { print; seen[$0] = 1 } else skip++ }
          else if (!(r in known)) { print; known[r] = 1 }
          else skip++ }
        END { print skip + 0 > sk }
    ' "$mrun" "$wrun" > "$tmpd/new"
    added=$(awk 'END {print NR}' "$tmpd/new"); skipped=$(cat "$tmpd/skip")
    if [ "$added" -gt 0 ]; then
        last=$(tail -c 1 "$mrun" | od -An -tx1 | tr -d ' ')
        if [ -s "$mrun" ] && [ "$last" != 0a ]; then printf '\n' >> "$mrun"; fi
        cat "$tmpd/new" >> "$mrun"
        git add -- "$runs" && git commit -q -m "runs.jsonl: $row runs" || { echo "merge_row: runs.jsonl commit failed" >&2; exit 2; }
    fi
fi
git -c protocol.file.allow=always submodule update -q >/dev/null 2>&1 || true

# 5. gate on the merged tree (stage seconds: build, c0gate, host, tests). Scope: pipeline and kitguard only when a tool, a test,
# the kit, build.sh or docker changed.
gate() { # <stage> <command>
    s=$(date +%s)
    PM_ROW=merge PM_LANE=merge sh -c "$2" > "$out/merge_fg_$1_$row.txt" 2>&1 || {
        echo "merge_row: refused: gate $1 failed (output $out/merge_fg_$1_$row.txt); main unchanged" >&2; exit 11; }
    eval "g_$1=$(( $(date +%s) - s ))"
}
# the daily audit (pm.d/audit.sh) turns the gate cache off after a FAIL; the merge still lands or is refused by its own gate
[ -f "$out/gate_nocache" ] && export PM_CACHE=off
gate build "${PM_FG_BUILD:-sh 3ds/build.sh}"
s=$(date +%s)
sh -c "${PM_FG_C0:-python3 3ds/tools/c0gate.py build3ds/lane-merge/pm_3ds.elf}" > "$out/merge_fg_c0_$row.txt" 2>&1
case "$(tail -n 1 "$out/merge_fg_c0_$row.txt")" in "c0gate calls 0 interp 0 state 0") ;; *)
    echo "merge_row: refused: gate c0gate failed (output $out/merge_fg_c0_$row.txt); main unchanged" >&2; exit 11 ;; esac
g_c0=$(( $(date +%s) - s ))
gate host "${PM_FG_HOST:-sh 3ds/tools/nd_host_test.sh}"
g_tests=0; scope=src
git diff --name-only "$pre" HEAD | grep -Eq '^(3ds/tools/|3ds/tests/|libs/ctr-devkit|3ds/build\.sh|docker/)' && scope=tools
if [ "$scope" = tools ]; then
    gate tests "${PM_FG_TESTS:-sh 3ds/tests/pipeline/run.sh all && sh 3ds/tests/kitguard/run.sh}"
fi

# 6. land: main moves to the merged tree, only when main is still where the gate started
cd "$top" || exit 2
[ "$(git rev-parse HEAD)" = "$pre" ] || { echo "merge_row: refused: main moved during the gate; nothing landed" >&2; exit 2; }
mh=$(git -C "$gwt" rev-parse HEAD)
git merge --ff-only -q "$mh" > "$tmpd/ff" 2>&1 || { cat "$tmpd/ff" >&2; echo "merge_row: refused: main cannot fast-forward (main folder changed)" >&2; exit 2; }

# 7. KITGUARD/PIPETEST: each kit folder of main is at its gitlink (git merge does not move a submodule checkout). Exit 10.
kitrc=0
while IFS='	' read -r ksha kpath; do
    [ -n "$ksha" ] || continue
    if ! git -C "$top" -c protocol.file.allow=always submodule update -q -- "$kpath" >/dev/null 2>&1 || [ "$(git -C "$top/$kpath" rev-parse HEAD 2>/dev/null)" != "$ksha" ]; then
        echo "merge_row: kit $kpath of main is not at its gitlink $ksha after the merge" >&2; kitrc=10
    fi
done < "$tmpd/subs"

# 8. remove the row worktree (wt_gc) and the branch (-d: only when merged)
if [ -n "${WT_GC:-}" ]; then sh "$WT_GC" --apply --only "$row"; else sh 3ds/tools/wt_gc.sh --apply --only "$row"; fi
gcrc=$?
if git branch -d "$row" >/dev/null 2>&1; then bstate=deleted; else bstate=kept; fi

# 9. summary
echo "merge_row: merged $row as $(git rev-parse --short HEAD) in $(( $(date +%s) - t0 )) s: merge $(( mt - t0 )) s, build $g_build s, c0gate $g_c0 s, host $g_host s, tests $g_tests s"
echo "merge_row: runs lines added $added, known skipped $skipped; wt_gc rc $gcrc; branch $row $bstate"
[ "$kitrc" -eq 0 ] || exit 10
exit 0
