#!/bin/sh
# HOSTTIER: fast
# MERGEQ: mergeq.py stop reasons, the status file and mergeq_check.sh. Fake merge_row (env MERGE_ROW) and fake git (env
# MERGEQ_GIT) in a temp folder. Each seeded fault must make the check print FAULT. Prints "mergeq ok".
set -e
ROOT=$(pwd)
T=/tmp/mergeq_t$$
rm -rf "$T"; mkdir -p "$T/build3ds/wt/A" "$T/build3ds/wt/B"
cat > "$T/fake_merge.sh" <<'EOF'
#!/bin/sh
# fake merge_row <row>: FAKE_MERGE = ok | conflict | kit | fail | hang
case "$FAKE_MERGE" in
  conflict) echo "merge_row: conflicts in:" >&2; echo "  3ds/src/x.c" >&2; exit 3 ;;
  kit) echo "merge_row: conflicts in:" >&2; echo "  libs/ctr-devkit" >&2; exit 3 ;;
  fail) echo "merge_row: refused: merged-tree gate failed" >&2; exit 11 ;;
  hang) n=0; while [ ! -f "$HANGREL" ] && [ $n -lt 600 ]; do sleep 0.05; n=$((n+1)); done; exit 0 ;; # HANGREL: the test writes it after the kill
  *) echo "merged $1"; exit 0 ;;
esac
EOF
cat > "$T/fake_git.sh" <<'EOF'
#!/bin/sh
# fake git for mergeq: FAKE_GIT = clean | row | outside | kit
case "$1" in
  merge) case "$2" in --abort) exit 0 ;; esac
         [ "$FAKE_GIT" = clean ] && exit 0
         echo "CONFLICT (fake)"; exit 1 ;;
  ls-files) case "$FAKE_GIT" in
              kit) printf '160000 1111 1\tlibs/ctr-devkit\n' ;;
              outside) printf '100644 2222 1\tdocs/x.md\n' ;;
              *) printf '100644 2222 1\t3ds/src/x.c\n' ;;
            esac ;;
  diff) echo 3ds/src/x.c ;;
  *) exit 2 ;;
esac
EOF
chmod +x "$T/fake_merge.sh" "$T/fake_git.sh"
cd "$T"
export HANGREL="$T/hangrel"
MQ="$ROOT/3ds/tools/mergeq.py"
CHK="$ROOT/3ds/tools/mergeq_check.sh"

# run_case <name> <FAKE_MERGE> <FAKE_GIT> <expected exit> ; sets $o and $rc
run_case() {
  o="$T/o_$1"; rm -rf "$o"; mkdir -p "$o"
  rc=0
  MERGE_ROW="$T/fake_merge.sh" MERGEQ_GIT="$T/fake_git.sh" FAKE_MERGE="$2" FAKE_GIT="$3" \
    python3 -I "$MQ" --out "$o" A B > "$o.log" 2>&1 || rc=$?
  if [ "$rc" != "$4" ]; then echo "FAIL $1: exit $rc, want $4"; cat "$o.log"; exit 1; fi
}

# OK path: both rows merge, state done, the check prints OK
run_case ok ok clean 0
grep -q '"state": "done"' "$o/status.json" || { echo "FAIL ok: state not done"; exit 1; }
grep -q '"rows_left": 0' "$o/status.json" || { echo "FAIL ok: rows_left"; exit 1; }
chk=$(sh "$CHK" "$o/status.json") || { echo "FAIL ok: check $chk"; exit 1; }
case "$chk" in OK*) ;; *) echo "FAIL ok: check $chk"; exit 1 ;; esac

# conflict in row files: git merge main conflicts in a row file -> stop, check FAULT
run_case conflict conflict row 3
grep -q 'STOP conflict_in_row_files' "$o/status.json" || { echo "FAIL conflict: reason"; exit 1; }
chk=$(sh "$CHK" "$o/status.json") && { echo "FAIL conflict: check passed: $chk"; exit 1; }
case "$chk" in FAULT*) ;; *) echo "FAIL conflict: check $chk"; exit 1 ;; esac

# conflict only in files the row did not change -> stop with conflict_outside_row
run_case outside conflict outside 3
grep -q 'STOP conflict_outside_row' "$o/status.json" || { echo "FAIL outside: reason"; exit 1; }
chk=$(sh "$CHK" "$o/status.json") && { echo "FAIL outside: check passed"; exit 1; }

# kit conflict: only a gitlink conflicts -> stop with kit_conflict
run_case kit kit kit 3
grep -q 'STOP kit_conflict' "$o/status.json" || { echo "FAIL kit: reason"; exit 1; }
chk=$(sh "$CHK" "$o/status.json") && { echo "FAIL kit: check passed"; exit 1; }

# gate fail: merge_row refuses with exit 11 -> stop with merge_gate, check FAULT
run_case fail fail clean 3
grep -q 'STOP merge_gate' "$o/status.json" || { echo "FAIL fail: reason"; exit 1; }
chk=$(sh "$CHK" "$o/status.json") && { echo "FAIL fail: check passed"; exit 1; }

# killed process: stop the queue while merge_row hangs; the pid is dead and the check prints FAULT
o="$T/o_kill"; rm -rf "$o"; mkdir -p "$o"
MERGE_ROW="$T/fake_merge.sh" MERGEQ_GIT="$T/fake_git.sh" FAKE_MERGE=hang FAKE_GIT=row \
  python3 -I "$MQ" --out "$o" A B > "$o.log" 2>&1 &
pid=$!
i=0
while [ "$i" -lt 200 ] && ! grep -q '"step": "merge_row A"' "$o/status.json" 2>/dev/null; do sleep 0.05; i=$((i+1)); done
kill -9 "$pid" 2>/dev/null || true
wait "$pid" 2>/dev/null || true
touch "$HANGREL" # the orphaned fake merge ends now
grep -q '"state": "running"' "$o/status.json" || { echo "FAIL kill: state not running"; exit 1; }
chk=$(sh "$CHK" "$o/status.json") && { echo "FAIL kill: check passed: $chk"; exit 1; }
case "$chk" in FAULT*dead*) ;; *) echo "FAIL kill: check $chk"; exit 1 ;; esac

# stale heartbeat: a running state with a live pid and a heartbeat 200 s old -> FAULT
now=$(date +%s)
printf '{"state": "running", "row": "A", "step": "merge_row A", "last_result": "", "heartbeat_unix": %d, "pid": %d, "rows_left": 2}\n' \
  $((now - 200)) "$$" > "$T/stale.json"
chk=$(sh "$CHK" "$T/stale.json") && { echo "FAIL stale: check passed"; exit 1; }
case "$chk" in FAULT*heartbeat*) ;; *) echo "FAIL stale: check $chk"; exit 1 ;; esac

cd "$ROOT"
rm -rf "$T"
echo "mergeq ok"
