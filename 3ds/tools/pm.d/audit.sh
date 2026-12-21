#!/bin/sh
# AUDIT (ws_PIPE3 S6): the daily cache audit of the newest main commit. Report only: it never blocks a merge or a push.
#   sh 3ds/tools/pm.d/audit.sh [--now]    run the audit when none ran today (--now: run it at once)
#   sh 3ds/tools/pm.d/audit.sh --status   print the last result (one line)
#   sh 3ds/tools/pm.d/audit.sh --nocache  exit 0 when the gate must run without cache (the last audit failed), else exit 1
# Steps, in order (every step runs; the first failure names the step, the rest still run):
#   cold  a cold build of the commit (no cache) equals the cached build byte for byte (bench.py base --check --cold)
#   test  every host unit with no cache (PM_HOSTSEL=all PM_CACHE=off nd_host_test.sh)
#   gen   generator cachecheck (PM_CACHE=check PM_KEY_ONLY=1 build.sh)
# Files in build3ds/out of the main folder (AUDIT_OUT): audit.json (commit, date, result, failed steps), audit_FAIL.txt (the
# report, only after a FAIL) and gate_nocache (the flag of a failed audit). A pass removes both. Exit 0 whenever the audit ran.
# Seams for the host test: AUDIT_COMMIT (skips git and the worktree; a step with no command then passes), AUDIT_DAY, AUDIT_OUT, AUDIT_CMD_COLD, AUDIT_CMD_TEST, AUDIT_CMD_GEN
# (a shell command line each, run with sh -c; unset: the real command).
# The steps run at the lowest priority (nice 19, ionice idle) and in a detached worktree of the commit.
mode=${1:-}
if [ -n "${AUDIT_OUT:-}" ]; then OUT=$AUDIT_OUT
else
    MAIN=$(cd "$(git rev-parse --git-common-dir)" && cd .. && pwd) || exit 2
    OUT=$MAIN/build3ds/out
fi
mkdir -p "$OUT" || exit 2
J=$OUT/audit.json; RPT=$OUT/audit_FAIL.txt; FLAG=$OUT/gate_nocache
case "$mode" in
    --nocache) [ -f "$FLAG" ]; exit $? ;;
    --status)
        if [ -f "$J" ]; then tr -d '\n' < "$J"; echo; else echo "audit: never ran"; fi
        exit 0 ;;
    ""|--now) ;;
    *) echo "usage: sh 3ds/tools/pm.d/audit.sh [--now|--status|--nocache]" >&2; exit 2 ;;
esac
day=${AUDIT_DAY:-$(date +%F)}
if [ "$mode" != --now ] && [ -f "$J" ] && grep -q "\"day\":\"$day\"" "$J"; then echo "audit: already ran on $day"; exit 0; fi
if [ -n "${AUDIT_COMMIT:-}" ]; then c=$AUDIT_COMMIT
else c=$(git -C "$MAIN" rev-parse main) || { echo "audit: no main commit" >&2; exit 2; }; fi

# the commit tree: a detached worktree (never the main folder, so a merge can run at the same time)
if [ -z "${AUDIT_COMMIT:-}" ]; then
    W=$MAIN/build3ds/wt/audit
    if [ -f "$W/.git" ]; then git -C "$W" checkout -q -f --detach "$c" && git -C "$W" clean -fdq || exit 2
    else rm -rf "$W"; git -C "$MAIN" worktree prune; git -C "$MAIN" worktree add -q --detach "$W" "$c" || exit 2; fi
    git -C "$W" -c protocol.file.allow=always submodule update --init libs/ctr-devkit >/dev/null 2>&1
    touch "$W/.wt_keep"; mkdir -p "$W/build3ds/out"
    PY=python3; command -v python3 >/dev/null 2>&1 || PY=python
    LOW="nice -n 19"; command -v ionice >/dev/null 2>&1 && LOW="$LOW ionice -c 3"
    : "${AUDIT_CMD_COLD:=cd '$W' && PM_ROW=AUDIT PM_LANE=audit PM_BUILD_CAP=1800 $LOW $PY 3ds/tools/bench.py base --check --commit $c --cold --row AUDIT}"
    : "${AUDIT_CMD_TEST:=cd '$W' && PM_ROW=AUDIT PM_LANE=audit PM_HOSTSEL=all PM_CACHE=off $LOW sh 3ds/tools/nd_host_test.sh}"
    : "${AUDIT_CMD_GEN:=cd '$W' && PM_ROW=AUDIT PM_LANE=audit PM_CACHE=check PM_KEY_ONLY=1 $LOW sh 3ds/build.sh}"
fi

failed=""; : > "$OUT/audit_run.txt"
for s in cold test gen; do
    eval "cmd=\${AUDIT_CMD_$(echo $s | tr a-z A-Z):-true}"
    echo "== audit $s: $cmd" >> "$OUT/audit_run.txt"
    sh -c "$cmd" > "$OUT/audit_$s.txt" 2>&1; rc=$?
    echo "== audit $s rc $rc" >> "$OUT/audit_run.txt"
    if [ "$rc" -ne 0 ]; then failed="$failed $s"; echo "$s rc $rc" >> "$OUT/audit_run.txt"; fi
done
if [ -z "$failed" ]; then
    printf '{"commit":"%s","day":"%s","result":"PASS","failed":""}\n' "$c" "$day" > "$J.tmp" && mv -f "$J.tmp" "$J"
    rm -f "$RPT" "$FLAG"
    echo "audit: PASS $c"
else
    failed=${failed# }
    printf '{"commit":"%s","day":"%s","result":"FAIL","failed":"%s"}\n' "$c" "$day" "$failed" > "$J.tmp" && mv -f "$J.tmp" "$J"
    { echo "audit FAIL commit $c day $day failed steps: $failed"
      for s in $failed; do echo "--- $s (last 20 lines of $OUT/audit_$s.txt)"; tail -n 20 "$OUT/audit_$s.txt"; done
      echo "The gate runs without cache until an audit passes. A merge is not blocked."; } > "$RPT"
    : > "$FLAG"
    echo "audit: FAIL $c steps: $failed (report $RPT)"
fi
exit 0
