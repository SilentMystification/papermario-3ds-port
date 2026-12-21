#!/bin/sh
# HOSTTIER: fast
# TOOLDET11: a run log with a "shot stale" line is a tool fault. bench.py shot_stale_seqs finds the seqs, retry_needed retries a
# tool:stale run once (its run identity is log_path and ts: every run of a row writes one shot folder), and a clean run is accepted.
# SEEDED: the old rule (the shot folder decides the new run) does not retry a new run in the same folder; the test must fail on it.
# Prints `staleretry ok` only when the real bench.py passes all cases and the seeded old rule fails case 2.
N=/tmp/staleretry; rm -rf $N; mkdir -p $N
fail=0
cat > $N/t.py <<'EOT'
import importlib.util, sys
spec = importlib.util.spec_from_file_location("bench", "3ds/tools/bench.py")
b = importlib.util.module_from_spec(spec)
spec.loader.exec_module(b)
stale_text = "shot read dma q 0 retry 0 lost 0 draws 87 seq 201 h 2e181830 zero 0\nshot diag eye 0 menu 0 grey 0 same 0 stale 0 h 2e181830 seq 201\nshot stale h 2e181830 prev 2e181830 draws 87 seq 202\nshot stale h 2e181830 prev 2e181830 draws 87 seq 203\n"
clean_text = "shot read dma q 0 retry 0 lost 0 draws 87 seq 201 h 20eac269 zero 0\nshot read dma q 0 retry 0 lost 0 draws 87 seq 202 h 2ed88d90 zero 0\n"
c1 = b.shot_stale_seqs(stale_text) == [202, 203] and b.shot_stale_seqs(clean_text) == []
prev = {"log_path": "lane/run1/last_log.txt", "ts": "T1", "shot_path": "shots/TOOLDET", "result": "log_pass"}
bad = {"log_path": "lane/run2/last_log.txt", "ts": "T2", "shot_path": "shots/TOOLDET", "result": "tool:stale"}
good = {"log_path": "lane/run2/last_log.txt", "ts": "T2", "shot_path": "shots/TOOLDET", "result": "log_pass"}
c2 = b.retry_needed(bad, prev)            # a stale run in the same shot folder as the previous run: retried
c3 = not b.retry_needed(bad, bad)         # the same record: not retried
c4 = not b.retry_needed(good, prev)       # a clean log_pass run, no frozen shots: accepted
c5 = b.retry_needed(bad, None)            # the first run of a row: retried
def old_rule(rec, prev):                  # the rule before TOOLDET11: the shot folder decides
    return bool(rec) and rec is not prev and rec.get("shot_path") != (prev or {}).get("shot_path") and rec.get("result") == "tool:stale"
seed = (not old_rule(bad, prev))          # the seeded old rule misses case 2
print("ok" if c1 and c2 and c3 and c4 and c5 and seed else "bad %r %r %r %r %r %r" % (c1, c2, c3, c4, c5, seed))
EOT
res=$(python3 -I $N/t.py) || { echo "staleretry FAIL run"; exit 1; }
[ "$res" = "ok" ] || { echo "staleretry FAIL ($res)"; exit 1; }
echo "staleretry ok"
