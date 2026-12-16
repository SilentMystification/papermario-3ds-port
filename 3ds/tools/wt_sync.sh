#!/bin/sh
# wt_sync.sh [--files | <from>]: the two bench-tool files (3ds/logs/test_budget.csv, 3ds/logs/perf/runs.jsonl) are tracked,
# and bench.py writes them in a worktree or in the main folder. A dirty copy blocks `git merge` and merge_row.
#   --files   commit the two files as the tool wrote them (no content change), fixed message, only when they differ from HEAD.
#             Run in the folder that holds them (merge_row runs it in the main folder before its clean check).
#   <from>    (default main) commit the two files as above, then `git merge --no-edit <from>` in the current worktree.
# Exit: 0 done (or nothing to commit); 1 commit failed; 2 merge refused or failed (the merge is aborted).
# Usage: sh 3ds/tools/wt_sync.sh [--files | <from>]
set -u
TOOLFILES="3ds/logs/test_budget.csv 3ds/logs/perf/runs.jsonl"
MSG="bench tool files: commit as written by bench.py (wt_sync)"
top=$(git rev-parse --show-toplevel 2>/dev/null) || { echo "wt_sync: not in a git repo" >&2; exit 2; }
cd "$top" || exit 2

commit_tool_files() {
    changed=""
    for f in $TOOLFILES; do
        [ -f "$f" ] || continue
        if ! git diff --quiet HEAD -- "$f" 2>/dev/null; then changed="$changed $f"; fi
    done
    [ -n "$changed" ] || return 0
    # shellcheck disable=SC2086
    git add -f -- $changed || return 1
    # shellcheck disable=SC2086
    git commit -q -m "$MSG" -- $changed || return 1
    echo "wt_sync: committed$changed"
    return 0
}

case "${1:-main}" in
    --files)
        commit_tool_files || { echo "wt_sync: commit of the tool files failed" >&2; exit 1; }
        exit 0 ;;
esac

from=${1:-main}
commit_tool_files || { echo "wt_sync: commit of the tool files failed" >&2; exit 1; }
mo=$(mktemp) || exit 2
if ! git merge --no-edit "$from" > "$mo" 2>&1; then
    cat "$mo" >&2
    rm -f "$mo"
    git merge --abort 2>/dev/null
    echo "wt_sync: merge of $from refused or failed, aborted" >&2
    exit 2
fi
rm -f "$mo"
echo "wt_sync: merged $from"
exit 0
