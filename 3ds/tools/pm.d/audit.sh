#!/bin/sh
# AUDIT (PIPE3 S6): the daily check of the newest main commit. Report only: it never blocks a merge or a push, and it exits 0 once it ran.
#   sh 3ds/tools/pm.d/audit.sh [--now]    run the audit once per day (--now: run it at once)
#   sh 3ds/tools/pm.d/audit.sh --status   print the result line
#   sh 3ds/tools/pm.d/audit.sh --nocache  exit 0 when the merge gate must run without cache (the last audit failed), else 1
# Steps (every step runs, a failed step does not stop the others):
#   host  every host unit, the slow tier too (sh 3ds/tools/nd_host_test.sh --all)
#   pipe  the pipeline tests (sh 3ds/tests/pipeline/run.sh all)
#   kit   kitguard (sh 3ds/tests/kitguard/run.sh)
# Output in build3ds/out of the main folder: audit.txt (ONE line: "audit <day> <commit> PASS" or "audit <day> <commit> FAIL <steps>"),
# audit_<step>.txt (the output of each step) and gate_nocache (only after a FAIL: merge_row.sh then runs its gate with PM_CACHE=off).
# A PASS removes gate_nocache. Seams for the host test: AUDIT_OUT, AUDIT_DAY, AUDIT_COMMIT, AUDIT_CMD_HOST, AUDIT_CMD_PIPE, AUDIT_CMD_KIT
# (a shell command each, run with sh -c; unset: the real command). The steps run in a throwaway worktree of the commit
# (build3ds/mg_audit) at the lowest priority.
mode=${1:-}
MAIN=$(cd "$(git rev-parse --git-common-dir)" && cd .. && pwd) || exit 2
OUT=${AUDIT_OUT:-$MAIN/build3ds/out}
mkdir -p "$OUT" || exit 2
RES=$OUT/audit.txt; FLAG=$OUT/gate_nocache
case "$mode" in
    --nocache) [ -f "$FLAG" ]; exit $? ;;
    --status)
        if [ -f "$RES" ]; then cat "$RES"; else echo "audit: never ran"; fi
        exit 0 ;;
    ""|--now) ;;
    *) echo "usage: sh 3ds/tools/pm.d/audit.sh [--now|--status|--nocache]" >&2; exit 2 ;;
esac
day=${AUDIT_DAY:-$(date +%F)}
if [ "$mode" != --now ] && [ -f "$RES" ] && [ "$(cut -d' ' -f2 "$RES")" = "$day" ]; then echo "audit: already ran on $day"; exit 0; fi
if [ -n "${AUDIT_COMMIT:-}" ]; then c=$AUDIT_COMMIT
else c=$(git -C "$MAIN" rev-parse main) || { echo "audit: no main commit" >&2; exit 2; }; fi
c8=$(printf '%s' "$c" | cut -c1-10)

LOW="nice -n 19"; command -v ionice >/dev/null 2>&1 && LOW="$LOW ionice -c 3"
W=$MAIN/build3ds/mg_audit
if [ -z "${AUDIT_COMMIT:-}" ]; then
    if [ -f "$W/.git" ]; then git -C "$W" checkout -q -f --detach "$c" && git -C "$W" clean -fdq || exit 2
    else rm -rf "$W"; git -C "$MAIN" worktree prune; git -C "$MAIN" worktree add -q --detach "$W" "$c" || exit 2; fi
    git -C "$W" -c protocol.file.allow=always submodule update -q --init libs/ctr-devkit >/dev/null 2>&1
    touch "$W/.wt_keep"
    : "${AUDIT_CMD_HOST:=cd '$W' && PM_ROW=AUDIT PM_LANE=audit $LOW sh 3ds/tools/nd_host_test.sh --all}"
    : "${AUDIT_CMD_PIPE:=cd '$W' && PM_ROW=AUDIT PM_LANE=audit $LOW sh 3ds/tests/pipeline/run.sh all}"
    : "${AUDIT_CMD_KIT:=cd '$W' && PM_ROW=AUDIT PM_LANE=audit $LOW sh 3ds/tests/kitguard/run.sh}"
fi

failed=""
for s in host pipe kit; do
    eval "cmd=\${AUDIT_CMD_$(echo $s | tr a-z A-Z):-true}"
    sh -c "$cmd" > "$OUT/audit_$s.txt" 2>&1; rc=$?
    [ "$rc" -eq 0 ] || failed="$failed $s"
done
if [ -z "$failed" ]; then
    echo "audit $day $c8 PASS" > "$RES.tmp" && mv -f "$RES.tmp" "$RES"
    rm -f "$FLAG"
    echo "audit: PASS $c8"
else
    failed=${failed# }
    echo "audit $day $c8 FAIL $failed" > "$RES.tmp" && mv -f "$RES.tmp" "$RES"
    : > "$FLAG"
    echo "audit: FAIL $c8 steps: $failed (output $OUT/audit_<step>.txt; the merge gate runs without cache)"
fi
exit 0
