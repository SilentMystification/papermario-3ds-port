#!/bin/sh
# merge_row.sh <row> <message-file>: merge the finished row branch <row> into main, append its new runs.jsonl lines,
# then remove the row worktree and the branch. Run in the main folder (Git Bash):
#   sh 3ds/tools/merge_row.sh <row> [<message-file>]   (no file: the message is built from the commit texts of the branch)
# Exit: 0 merged (summary printed); 2 refused (main dirty, branch missing, not on main); 3 conflict other than the row
# file and runs.jsonl (or merge-tree failed); 4 conflict marker line added on the branch; 5 merge failed and aborted (or
# runs commit failed); 6 branch kept (not merged, or still checked out); 7 merged, but the post-merge check was not queued;
# 8 refused: the post-merge check of main failed (build3ds/out/postmerge_FAIL.txt, POSTASYNC).
# 9 refused: a submodule commit the row sets is not in main's module store (KITGUARD: fetched first when the row has it).
# 10 merged, but a kit folder of main is not at the gitlink of the merged HEAD (PIPETEST: step 4b updates it).
# 11 refused: the FAST gate (PIPE2: build, c0gate 0 0 0, affected host units) failed; main is reset to the pre-merge HEAD.
# WT_GC: a wt_gc.sh replacement read by the host test (run as: sh "$WT_GC" --apply --only <row>).
# POSTMERGE_BG: a postmerge_bg.sh path read by the host test (run as: sh "$POSTMERGE_BG" --queue <commit>).
# BASE_ADOPT: a bench.py base --adopt replacement read by the host test (BASEREUSE; run as: <cmd> <row> --commit <c> --parent <p>).
set -u
row=${1:-}; msg=${2:-}
if [ -z "$row" ]; then echo "usage: sh 3ds/tools/merge_row.sh <row> [<message-file>]" >&2; exit 2; fi
here=$(pwd)
if [ -n "$msg" ]; then case "$msg" in /*|[A-Za-z]:*) ;; *) msg="$here/$msg" ;; esac; fi
top=$(git rev-parse --show-toplevel 2>/dev/null) || { echo "merge_row: refused: not in a git repo" >&2; exit 2; }
cd "$top" || exit 2
rowfile="docs/handoff/row_$row.md"
tmpd=$(mktemp -d) || exit 2
trap 'rm -rf "$tmpd"' EXIT

# 0. no message file: build it from the branch (subject of the head commit, then the commit texts, 60 lines at most)
if [ -z "$msg" ]; then
    msg="$tmpd/msg"
    {
        printf 'Merge %s (ws_%s): %s

' "$row" "$row" "$(git log -1 --format=%s "refs/heads/$row" 2>/dev/null | cut -c1-200)"
        git log --reverse --format='%h %s%n%b' "main..refs/heads/$row" 2>/dev/null | awk 'NF' | head -60
    } > "$msg"
fi

# 1. refuse. WTSYNC: the two bench-tool files (test_budget.csv, runs.jsonl) dirty on main are committed as the tool wrote them
# (wt_sync.sh --files, fixed message) first, so a tool write alone does not refuse the merge.
if [ "$(git symbolic-ref --short -q HEAD || true)" = main ]; then
    sh 3ds/tools/wt_sync.sh --files || { echo "merge_row: refused: the bench-tool files could not be committed" >&2; exit 2; }
fi
if [ -n "$(git status --porcelain)" ]; then
    echo "merge_row: refused: main folder has uncommitted or untracked files" >&2; exit 2
fi
# POSTASYNC: a failed post-merge check stops the merge lane until a full check passes on a newer main commit (postmerge_bg.sh)
if [ -f build3ds/out/postmerge_FAIL.txt ]; then
    echo "merge_row: refused: the post-merge check of main failed (build3ds/out/postmerge_FAIL.txt):" >&2
    sed 's/^/  /' build3ds/out/postmerge_FAIL.txt >&2; exit 8
fi
if ! git rev-parse --verify -q "refs/heads/$row" >/dev/null; then
    echo "merge_row: refused: branch $row does not exist" >&2; exit 2
fi
cur=$(git symbolic-ref --short -q HEAD || true)
if [ "$cur" != main ]; then
    echo "merge_row: refused: current branch is '$cur', not main" >&2; exit 2
fi

# 2. conflict check without touching the tree
git merge-tree --write-tree --name-only main "$row" > "$tmpd/mt" 2>/dev/null; rc=$?
case $rc in
    0) ;;
    1)
        conf=$(awk 'NR>1 && /^$/ {exit} NR>1 {print}' "$tmpd/mt")
        n=$(printf '%s\n' "$conf" | awk 'NF {n++} END {print n+0}')
        # TOOLB4 (S7TEX1): runs.jsonl may conflict; step 4 takes main's version of it and step 5 appends the row lines
        bad=$(printf '%s\n' "$conf" | awk -v r="$rowfile" -v j=3ds/logs/perf/runs.jsonl 'NF && $0 != r && $0 != j')
        if [ "$n" -lt 1 ] || [ -n "$bad" ]; then
            echo "merge_row: conflicts in:" >&2
            printf '%s\n' "$conf" | sed 's/^/  /' >&2
            exit 3
        fi ;;
    *) echo "merge_row: merge-tree failed rc=$rc" >&2; exit 3 ;;
esac

# 2b. KITGUARD: each submodule gitlink the row sets (base..row, new mode 160000) must be a commit of main's module store
# before the merge. The row worktree's submodule holds the commit (its module store goes away with the worktree): fetch it
# into main's store as branch row-<row>. Refused (exit 9) while the commit is still missing.
base=$(git merge-base main "$row" 2>/dev/null) || base=
if [ -n "$base" ]; then
    git diff --raw --no-abbrev "$base" "$row" | awk -F'\t' '{ split($1, a, " "); if (a[2] == "160000" && a[4] !~ /^0+$/) print a[4] "\t" $2 }' > "$tmpd/subs"
else
    : > "$tmpd/subs"
fi
while IFS='	' read -r sha spath; do
    [ -n "$sha" ] || continue
    if [ ! -e "$top/$spath/.git" ]; then
        echo "merge_row: refused: submodule $spath is not checked out in main (cannot hold $sha)" >&2; exit 9
    fi
    if ! git -C "$top/$spath" cat-file -e "$sha^{commit}" 2>/dev/null; then
        wsub="$top/build3ds/wt/$row/$spath"
        wgd=$(git -C "$wsub" rev-parse --absolute-git-dir 2>/dev/null) || wgd=
        if [ -z "$wgd" ] || ! git -C "$wgd" cat-file -e "$sha^{commit}" 2>/dev/null; then
            echo "merge_row: refused: submodule $spath commit $sha is not in the row worktree or main" >&2; exit 9
        fi
        git -C "$wgd" branch -f "row-$row" "$sha" >/dev/null 2>&1 || true
        git -C "$top/$spath" fetch -q "$wgd" "+refs/heads/row-$row:refs/heads/row-$row" >/dev/null 2>&1 || true
        if ! git -C "$top/$spath" cat-file -e "$sha^{commit}" 2>/dev/null; then
            echo "merge_row: refused: submodule $spath commit $sha is not in main's module store after fetch" >&2; exit 9
        fi
        echo "merge_row: submodule $spath commit $sha fetched into main's store (branch row-$row)"
    fi
done < "$tmpd/subs"

# 3. conflict markers added on the branch
marks=$(git diff "main...$row" | awk '/^\+\+\+ /{f=$2; sub(/^b\//,"",f)} /^\+(<<<<<<<|=======|>>>>>>>)( |$)/{print f": "substr($0,2)}')
if [ -n "$marks" ]; then
    echo "merge_row: conflict marker lines added on $row:" >&2
    printf '%s\n' "$marks" >&2
    exit 4
fi

# 4. merge (the row file deleted on the branch and edited on main is the one conflict allowed; TOOLB4 (S7TEX1): runs.jsonl
# conflicts are resolved with main's version, the row lines come in step 5)
pre=$(git rev-parse HEAD)
if ! git merge --no-ff -F "$msg" "$row" > "$tmpd/merge" 2>&1; then
    unm=$(git diff --name-only --diff-filter=U)
    runs=3ds/logs/perf/runs.jsonl
    other=$(printf '%s\n' "$unm" | awk -v r="$rowfile" -v j="$runs" 'NF && $0 != r && $0 != j')
    res=ok
    [ -n "$unm" ] && [ -z "$other" ] || res=fail
    if [ "$res" = ok ] && printf '%s\n' "$unm" | grep -qx "$runs"; then
        git checkout -q --ours -- "$runs" && git add -f -- "$runs" || res=fail
    fi
    if [ "$res" = ok ] && printf '%s\n' "$unm" | grep -qx "$rowfile"; then
        git rm -q "$rowfile" || res=fail
    fi
    if [ "$res" = ok ] && git commit -q --no-edit -F "$msg"; then
        :
    else
        cat "$tmpd/merge" >&2
        git merge --abort
        echo "merge_row: merge of $row failed, aborted; unmerged: $(printf '%s' "$unm" | tr '\n' ' ')" >&2
        exit 5
    fi
fi
mhash=$(git rev-parse --short HEAD)

# PIPETEST: the kit folder of main is the gitlink of the merged HEAD (git merge does not move a submodule checkout). Its commit is
# in main's store (step 2b). Refused after the merge: exit 10 (merged, the kit folder is not at its gitlink).
kitrc=0
while IFS='	' read -r ksha kpath; do
    [ -n "$ksha" ] || continue
    if ! git -C "$top" -c protocol.file.allow=always submodule update -q -- "$kpath" >/dev/null 2>&1 || [ "$(git -C "$top/$kpath" rev-parse HEAD 2>/dev/null)" != "$ksha" ]; then
        echo "merge_row: kit $kpath of main is not at its gitlink $ksha after the merge" >&2; kitrc=10
    fi
done < "$tmpd/subs"

# 4c. PIPE2 FAST gate (the tier table of docs/handoff/ws_PIPE2.md): the merged tree builds incrementally, c0gate of its ELF is
# 0 0 0, and the host units whose inputs changed pass (nd_host_test.sh default: the hit units are skipped). No cold build, no full
# test set: those are the AUDIT, run async by postmerge_bg.sh (never waited for here). A failure resets main to the pre-merge
# HEAD and the kit folders to their gitlinks; the branch and the row worktree stay. Exit 11. PM_FASTGATE=0 skips it (not for merges).
# PM_FG_BUILD, PM_FG_C0, PM_FG_HOST, PM_FG_TESTS: the four gate commands (a shell command line; unset: the real ones, the pipeline fixture stubs them).
if [ "${PM_FASTGATE:-1}" = 1 ]; then
    fgo="$top/build3ds/out"; mkdir -p "$fgo"
    fg_fail() { # <stage> <output file>
        git reset -q --hard "$pre" && git -c protocol.file.allow=always submodule update -q >/dev/null 2>&1
        echo "merge_row: refused: FAST gate failed at $1 (output $2); main reset to $(git rev-parse --short HEAD)" >&2
        exit 11
    }
    fg_t=$(date +%s)
    PM_ROW=merge PM_LANE=merge sh -c "${PM_FG_BUILD:-sh 3ds/build.sh}" > "$fgo/merge_fg_build_$row.txt" 2>&1 || fg_fail build "$fgo/merge_fg_build_$row.txt"
    echo "merge_row: FAST gate build $(( $(date +%s) - fg_t )) s"
    sh -c "${PM_FG_C0:-python3 3ds/tools/c0gate.py build3ds/lane-merge/pm_3ds.elf}" > "$fgo/merge_fg_c0_$row.txt" 2>&1
    case "$(tail -n 1 "$fgo/merge_fg_c0_$row.txt")" in "c0gate calls 0 interp 0 state 0") ;; *) fg_fail c0gate "$fgo/merge_fg_c0_$row.txt" ;; esac
    fg_t=$(date +%s)
    PM_ROW=merge PM_LANE=merge sh -c "${PM_FG_HOST:-sh 3ds/tools/nd_host_test.sh}" > "$fgo/merge_fg_host_$row.txt" 2>&1 || fg_fail host "$fgo/merge_fg_host_$row.txt"
    echo "merge_row: FAST gate host units $(( $(date +%s) - fg_t )) s"
    # the pipeline tests and kitguard on the merged tree: a broken tool or fixture never lands on main (PIPE2 rule)
    fg_t=$(date +%s)
    PM_ROW=merge PM_LANE=merge sh -c "${PM_FG_TESTS:-sh 3ds/tests/pipeline/run.sh all && sh 3ds/tests/kitguard/run.sh}" > "$fgo/merge_fg_tests_$row.txt" 2>&1 || fg_fail tests "$fgo/merge_fg_tests_$row.txt"
    echo "merge_row: FAST gate pipeline and kitguard $(( $(date +%s) - fg_t )) s"
fi

# 5. runs.jsonl: lines of the row worktree copy whose run_id main does not have, appended in file order. POSTASYNC: also the
# lines of the post-merge checks (build3ds/out/postmerge_runs.jsonl, taken by one rename; a file still open stays for the next merge)
wrun="$top/build3ds/wt/$row/3ds/logs/perf/runs.jsonl"
mrun="$top/3ds/logs/perf/runs.jsonl"
pmr="$top/build3ds/out/postmerge_runs.jsonl"
added=0; skipped=0
: > "$tmpd/src"
if [ -f "$wrun" ]; then cat "$wrun" >> "$tmpd/src"; printf '
' >> "$tmpd/src"; fi
if [ -f "$pmr" ] && mv -f "$pmr" "$tmpd/pmr" 2>/dev/null; then cat "$tmpd/pmr" >> "$tmpd/src"; fi
if [ -s "$tmpd/src" ]; then
    awk -v sk="$tmpd/skip" '
        function rid(s,  v) {
            if (match(s, /"run_id":[^,}]*/)) { v = substr(s, RSTART + 9, RLENGTH - 9); gsub(/\r/, "", v); return v }
            return ""
        }
        FNR == NR { r = rid($0); if (r != "") known[r] = 1; else seen[$0] = 1; next }
        $0 == "" || $0 == "\r" { next }
        # TOOLB4: a note line (no run_id) is appended only when main has no equal line
        { r = rid($0)
          if (r == "") { if (!($0 in seen)) { print; seen[$0] = 1 } else skip++ }
          else if (!(r in known)) { print; known[r] = 1 }
          else skip++ }
        END { print skip + 0 > sk }
    ' "$mrun" "$tmpd/src" > "$tmpd/new"
    added=$(awk 'END {print NR}' "$tmpd/new")
    skipped=$(cat "$tmpd/skip")
    if [ "$added" -gt 0 ]; then
        last=$(tail -c 1 "$mrun" | od -An -tx1 | tr -d ' ')
        if [ -s "$mrun" ] && [ "$last" != 0a ]; then printf '\n' >> "$mrun"; fi
        cat "$tmpd/new" >> "$mrun"
        git add -- 3ds/logs/perf/runs.jsonl
        if ! git commit -q -m "runs.jsonl: $row runs"; then
            [ -f "$tmpd/pmr" ] && cat "$tmpd/pmr" >> "$pmr"
            echo "merge_row: runs.jsonl commit failed" >&2; exit 5
        fi
    fi
fi

# BASEREUSE: the cmp pass records of the row give its benches a base at the merge commit (bench.py base --adopt). Before step 6:
# the branch ref is still there. Refusals are printed; the exit code does not change.
PY=python; command -v python >/dev/null 2>&1 || PY=python3
adtxt=$(${BASE_ADOPT:-$PY 3ds/tools/bench.py base --adopt} "$row" --commit "$(git rev-parse HEAD)" --parent "$(git rev-parse "$mhash^1")" 2>&1 | tr "\n" " " | cut -c1-600)

# 6. remove the row worktree (wt_gc) and the branch (-d: only when merged)
if [ -n "${WT_GC:-}" ]; then sh "$WT_GC" --apply --only "$row"; else sh 3ds/tools/wt_gc.sh --apply --only "$row"; fi
gcrc=$?
sh 3ds/tools/disk_guard.sh || echo "merge_row: disk guard rc $? (DISKGC)" # DISKGC: after a merge, the guard runs (a low disk is printed, the merge stands)
if git branch -d "$row" >/dev/null 2>&1; then bstate=deleted; else bstate=kept; fi

# 8. POSTASYNC: the post-merge check of the new main commit (3ds/tools/post_merge.sh) runs detached: postmerge_bg.sh queues it
# and returns at once (one runner at a time, in the worktree build3ds/wt/postmerge). Output: build3ds/out/post_merge_<hash>.txt;
# a failure writes build3ds/out/postmerge_FAIL.txt (this script and push_3ds.sh refuse while it exists).
pmrc=0
if pq=$(sh "${POSTMERGE_BG:-3ds/tools/postmerge_bg.sh}" --queue "$(git rev-parse HEAD)" 2>&1); then
    pmtxt="post_merge queued $(git rev-parse --short HEAD)"
else
    pmrc=1; pmtxt="POST_MERGE NOT QUEUED: $pq"
fi

# 7. summary
echo "merge_row: merge $mhash of $row; runs lines added $added, known skipped $skipped; wt_gc rc $gcrc; branch $row $bstate; $pmtxt"
echo "merge_row: base adopt: $adtxt"  # BASEREUSE
if [ "$bstate" = kept ]; then
    echo "merge_row: branch $row kept: not merged into main, or still checked out" >&2
    exit 6
fi
if [ "$pmrc" -ne 0 ]; then
    echo "merge_row: merged, but the post-merge check was not queued: run sh 3ds/tools/postmerge_bg.sh --queue" >&2
    exit 7
fi
if [ "$kitrc" -ne 0 ]; then exit 10; fi
exit 0
