#!/bin/sh
# merge_row.sh <row> [<message-file>]: merge the finished branch <row> into main. Run in the main folder:
#   sh 3ds/tools/merge_row.sh <row> [<message-file>]
# The merge and its gate run in a throwaway worktree of main (build3ds/mg_<row>). main moves (ff-only) only when the gate passes.
# Exit: 0 merged; 2 refused (main dirty or moved, branch missing, not on main); 3 conflict (files printed, main untouched);
# 9 refused: a gitlink the row sets is not on the kit main; 10 merged, but a kit folder of main is not at its gitlink;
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
# mgit: git with no prompt, no stdin and a time bound (a hung git child blocked the merge for 15 min, PIPE4)
mgit() { GIT_TERMINAL_PROMPT=0 timeout "${MR_GIT_TIMEOUT:-120}" git -c protocol.file.allow=always "$@" </dev/null; }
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

# 2. KIT (PIPE4 C): a row never carries a kit commit. Each gitlink the row sets must be a commit on the kit main (branch main
# of the kit in main's store). Otherwise refused, exit 9: the kit change lands on the kit main first.
base=$(git merge-base main "$row") || base=
git diff --raw --no-abbrev "$base" "$row" | awk -F'\t' '{ split($1, a, " "); if (a[2] == "160000" && a[4] !~ /^0+$/) print a[4] "\t" $2 }' > "$tmpd/subs"
while IFS='	' read -r sha spath; do
    [ -n "$sha" ] || continue
    git -C "$top/$spath" merge-base --is-ancestor "$sha" main 2>/dev/null || {
        echo "merge_row: refused: kit $spath commit $sha is not on the kit main; land the kit change on the kit main first, then move the gitlink" >&2; exit 9; }
done < "$tmpd/subs"

# 2b. PIPE10 conflict pre-check: git merge-tree of main and the row, before any worktree or gate. A conflict returns at
# once (exit 3, the files printed, main untouched). Exit 1 of merge-tree is a conflict; any other failure refuses.
pc=$(git merge-tree --write-tree --name-only --no-messages "$pre" "$row" 2>&1); pr=$?
if [ "$pr" = 1 ]; then
    echo "merge_row: conflict pre-check: conflicts in:" >&2; printf '%s\n' "$pc" | tail -n +2 | sed 's/^/  /' >&2; exit 3
fi
[ "$pr" = 0 ] || { echo "merge_row: refused: merge-tree failed: $pc" >&2; exit 2; }

# GATETIME (PIPE12): code=1 when the row changes a file outside docs/ and build3ds/ (the gate time budget counts only code merges).
# Taken here: the row branch is deleted in step 7.
gcode=0; git diff --name-only "${base:-$pre}" "$row" 2>/dev/null | grep -q -v -E '^(docs/|build3ds/)' && gcode=1
# 3. merge in the throwaway worktree of main
cleanup_gwt; git worktree add -q --detach "$gwt" "$pre" || { echo "merge_row: refused: worktree of main failed" >&2; exit 2; }
cd "$gwt" || exit 2
if ! git merge --no-ff -q -F "$msg" "$row" > "$tmpd/merge" 2>&1; then
    echo "merge_row: conflicts in:" >&2; git diff --name-only --diff-filter=U | sed 's/^/  /' >&2
    exit 3
fi
mt=$(date +%s)
# kit checkout in the gate tree: only the submodule folders main has checked out. A plain `submodule update` clones every
# active submodule (one not checked out in main too) from its URL: it hung 15 min on a network fetch (PIPE4 fault). Bounded:
# no prompt, no stdin, MR_GIT_TIMEOUT s (default 120) per git call.
for p in $(git -C "$gwt" ls-files -s | awk '$1 == 160000 {print $4}'); do
    case "$p" in reference/*) continue ;; esac
    [ -e "$top/$p/.git" ] || continue
    # the URL is main's own kit folder (local): the clone reads main's kit store, never the network
    GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0="submodule.$p.url" GIT_CONFIG_VALUE_0="$top/$p" \
        mgit -C "$gwt" submodule update --init -q -- "$p" >/dev/null 2>&1 || {
        echo "merge_row: refused: kit $p checkout in the gate tree failed or timed out (MR_GIT_TIMEOUT ${MR_GIT_TIMEOUT:-120} s); main unchanged" >&2; exit 11; }
done

# 4. gate on the merged tree. PIPE10: build, host and tests run in parallel (none reads the build output); c0gate waits
# for the build only. Gate time = max(build, host, tests) + c0gate. A stage writes its rc and seconds to $tmpd.
# Scope: pipeline and kitguard only when a tool, a test, the kit, build.sh or docker changed.
# the daily audit (pm.d/audit.sh) turns the gate cache off after a FAIL; the merge still lands or is refused by its own gate
[ -f "$out/gate_nocache" ] && export PM_CACHE=off
g_build=0; g_c0=0; g_host=0; g_tests=0; scope=src
# FAST1 SCOPE: the pipeline and kitguard tests read 3ds/tools (the fixture copies all of it), build.sh, the kit, docker and their own
# folders only. A change to another unit folder of 3ds/tests (host.d and the rest) runs no pipeline stage. Coverage: host.d/scopecover.sh.
TOOLS_RE='^(3ds/tools/|3ds/tests/(pipeline|pipetest|lib|kitguard|artcache|cachekey|buildcount)/|3ds/tests/fixcheck\.sh$|3ds/build\.sh|libs/ctr-devkit|docker/)'
git diff --name-only "$pre" HEAD | grep -Eq "$TOOLS_RE" && scope=tools
# PIPE9: the gate runs with no lane (PM_LANE empty): its build number and output match main's (the push-build hit). Its c0gate
# reads build3ds/pm_3ds.elf.
gate_bg() { # <stage> <command>: background; rc and seconds go to $tmpd/rc_<stage> and $tmpd/g_<stage>
    ( s=$(date +%s); PM_ROW=merge PM_LANE= sh -c "$2" > "$out/merge_fg_$1_$row.txt" 2>&1; echo $? > "$tmpd/rc_$1"
      echo $(( $(date +%s) - s )) > "$tmpd/g_$1" ) &
}
gate_bg build "${PM_FG_BUILD:-sh 3ds/build.sh}"; pb=$!
gate_bg host "${PM_FG_HOST:-sh 3ds/tools/nd_host_test.sh}"
[ "$scope" = tools ] && gate_bg tests "${PM_FG_TESTS:-sh 3ds/tests/pipeline/run.sh all && sh 3ds/tests/kitguard/run.sh}"
wait "$pb"
gate_rc() { # <stage>: refuse (exit 11) when the stage rc is not 0; sets g_<stage> from its seconds
    [ "$(cat "$tmpd/rc_$1" 2>/dev/null)" = 0 ] || { wait; echo "merge_row: refused: gate $1 failed (output $out/merge_fg_$1_$row.txt); main unchanged" >&2; exit 11; }
    eval "g_$1=$(cat "$tmpd/g_$1")"
}
gate_rc build
# 4b. PIPE10 memcheck: the margin (KB) of the gated build against the margin recorded for the main commit the gate started
# from (build3ds/out/memcheck_main.txt: "<commit> <margin>", written when a row lands). Below the parent margin is a
# regression: refused, exit 11. A standing OVER (below the safety) is not a gate failure. No record for $pre: not judged.
mc=$(head -n 1 "$gwt/build3ds/memcheck_line.txt" 2>/dev/null | sed -n 's/.* margin \(-*[0-9][0-9]*\) .*/\1/p')
pmrec=$(cat "$out/memcheck_main.txt" 2>/dev/null); pm_commit=${pmrec%% *}; pm_margin=${pmrec#* }
if [ -z "$mc" ]; then echo "merge_row: memcheck: no margin line in the gated build (not judged)" >&2
elif [ "$pm_commit" = "$pre" ] && [ -n "$pm_margin" ] && [ "$mc" -lt "$pm_margin" ]; then
    wait; echo "merge_row: refused: gate memcheck: margin $mc KB is below the parent margin $pm_margin KB (a regression); main unchanged" >&2; exit 11
else echo "merge_row: memcheck margin $mc KB (parent margin ${pm_margin:-none} KB)"; fi
c0_stage() { # the c0gate of the gate elf (build3ds/pm_3ds.elf, PIPE9); refused (exit 11) unless its last line is the zero line
    s=$(date +%s)
    sh -c "${PM_FG_C0:-python3 3ds/tools/c0gate.py build3ds/pm_3ds.elf}" > "$out/merge_fg_c0_$row.txt" 2>&1
    case "$(tail -n 1 "$out/merge_fg_c0_$row.txt")" in "c0gate calls 0 interp 0 state 0") ;; *)
        wait; echo "merge_row: refused: gate c0gate failed (output $out/merge_fg_c0_$row.txt); main unchanged" >&2; exit 11 ;; esac
    g_c0=$(( $(date +%s) - s ))
}
c0_stage
wait
gate_rc host
[ "$scope" = tools ] && gate_rc tests

# 5. land: main moves to the merged tree. PIPE10: when main moved during the gate, the row is merged onto the new main if
# (a) the new main commits touch only docs/handoff (the code is the gated code: no re-gate), or (b) they touch no file the
# row changes (c0gate re-runs on the gated elf). Otherwise refused, nothing landed.
cd "$top" || exit 2
now=$(git rev-parse HEAD)
if [ "$now" != "$pre" ]; then
    git diff --name-only "$pre" "$now" | sort -u > "$tmpd/newf"
    git diff --name-only "$base" "$row" | sort -u > "$tmpd/rowf"
    if grep -v '^docs/handoff/' "$tmpd/newf" | grep -q .; then
        [ -z "$(comm -12 "$tmpd/newf" "$tmpd/rowf")" ] || { echo "merge_row: refused: main moved during the gate and its commits change files the row changes; nothing landed" >&2; exit 2; }
        c0_stage
    fi
    git -C "$gwt" checkout -q --detach "$now" && git -C "$gwt" merge --no-ff -q -F "$msg" "$row" > "$tmpd/merge2" 2>&1 || {
        cat "$tmpd/merge2" >&2; echo "merge_row: refused: main moved during the gate and the merge onto it conflicts; nothing landed" >&2; exit 2; }
    echo "merge_row: main moved to $(git rev-parse --short "$now") during the gate; row merged onto it" >&2
fi
git merge --ff-only -q "$(git -C "$gwt" rev-parse HEAD)" > "$tmpd/ff" 2>&1 || { cat "$tmpd/ff" >&2; echo "merge_row: refused: main cannot fast-forward (main folder changed)" >&2; exit 2; }

# 6. KIT: each kit folder of main is at its gitlink (git merge does not move a submodule checkout). Exit 10.
kitrc=0
while IFS='	' read -r ksha kpath; do
    [ -n "$ksha" ] || continue
    if ! mgit -C "$top" submodule update -q -- "$kpath" >/dev/null 2>&1 || [ "$(git -C "$top/$kpath" rev-parse HEAD 2>/dev/null)" != "$ksha" ]; then
        echo "merge_row: kit $kpath of main is not at its gitlink $ksha after the merge" >&2; kitrc=10
    fi
done < "$tmpd/subs"

# 7. remove the row worktree (wt_gc) and the branch (-d: only when merged)
if [ -n "${WT_GC:-}" ]; then sh "$WT_GC" --apply --only "$row"; else sh 3ds/tools/wt_gc.sh --apply --only "$row"; fi
gcrc=$?
if git branch -d "$row" >/dev/null 2>&1; then bstate=deleted; else bstate=kept; fi

# 8. the margin of the landed main (the parent margin of the next gate; PIPE10 memcheck), then the summary (seconds per stage).
[ -n "$mc" ] && printf '%s %s\n' "$(git rev-parse HEAD)" "$mc" > "$out/memcheck_main.txt"
# merge_time_<row>.txt: the stage seconds of the last merged gate (read by `sh 3ds/pm status`)
printf 'build=%s c0=%s host=%s tests=%s total=%s code=%s\n' "$g_build" "$g_c0" "$g_host" "$g_tests" "$(( $(date +%s) - t0 ))" "$gcode" > "$out/merge_time_$row.txt"
echo "merge_row: merged $row as $(git rev-parse --short HEAD) in $(( $(date +%s) - t0 )) s: merge $(( mt - t0 )) s, build $g_build s, c0gate $g_c0 s, host $g_host s, tests $g_tests s"
echo "merge_row: wt_gc rc $gcrc; branch $row $bstate"
[ "$kitrc" -eq 0 ] || exit 10
exit 0
