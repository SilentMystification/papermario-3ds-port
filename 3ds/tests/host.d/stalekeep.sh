#!/bin/sh
# HOSTTIER: fast
# BASE3 (STALEKEEP): a run log with a "shot stale" line keeps its run folder (game output and shots) under the stale dir before the
# ingest and the cleanup remove it. keep_stale_run (bench.py) copies the folder; a clean log keeps nothing.
# SEEDED: the old rule (the cleanup removes the folder, nothing is copied) must fail case 1.
# Prints `stalekeep ok` only when the real bench.py passes all cases and the seeded old rule fails case 1.
N=/tmp/stalekeep; rm -rf $N; mkdir -p $N
cat > $N/t.py <<'EOT'
import importlib.util, os, pathlib, shutil, tempfile
spec = importlib.util.spec_from_file_location("bench", "3ds/tools/bench.py")
b = importlib.util.module_from_spec(spec)
spec.loader.exec_module(b)
base = pathlib.Path(tempfile.mkdtemp(prefix="sk_"))
def mk_slot(name):
    s = pathlib.Path(tempfile.mkdtemp(prefix=name + "_", dir=base))
    (s / "shots").mkdir(parents=True)
    (s / "last_log.txt").write_text("game log\n", encoding="utf-8")
    (s / "shots" / "0202_a.bin").write_bytes(b"x" * 16)
    return s
stale_text = "shot diag eye 0 menu 0\nshot stale h 2e181830 prev 2e181830 draws 87 seq 202\nshot stale h 2e181830 prev 2e181830 draws 87 seq 203\n"
clean_text = "shot read dma q 0 retry 0 lost 0 draws 87 seq 201 h 20eac269 zero 0\n"
root = base / "stale_logs"
def case1(keep):
    s = mk_slot("slot1")
    d = keep(s, stale_text, "BASE3", "spot_mac01_det", stale_dir=root)
    return d is not None and (d / "run" / "last_log.txt").read_text(encoding="utf-8") == "game log\n" \
        and (d / "run" / "shots" / "0202_a.bin").stat().st_size == 16 and "stale seqs 202,203" in (d / "info.txt").read_text(encoding="utf-8")
# case 1: a stale log keeps its folder: the run folder, its log and shots are copied, info names the seqs
c1 = case1(b.keep_stale_run)
# case 2: a clean log keeps nothing
c2 = b.keep_stale_run(mk_slot("slot2"), clean_text, "BASE3", "spot_mac01_det", stale_dir=root) is None
# case 3: two stale runs get two kept folders
d3 = b.keep_stale_run(mk_slot("slot3"), stale_text, "BASE3", "spot_mac01_det", stale_dir=root)
d4 = b.keep_stale_run(mk_slot("slot4"), stale_text, "BASE3", "spot_mac01_det", stale_dir=root)
c3 = d3 is not None and d4 is not None and d3 != d4
# case 4: the default dir is the main folder (absolute), unless PM_STALE_DIR is set
c4 = str(b.STALE_DIR).startswith("/home/andrew/Documents/GitHub/papermario-3ds-port/build3ds/out/stale_logs") or bool(os.environ.get("PM_STALE_DIR"))
# seeded: the old rule keeps nothing, so case 1 must fail on it
def old_rule(slot, text, row, scenario, stale_dir=None):
    return None
seed_fails = not case1(old_rule)
print("ok" if c1 and c2 and c3 and c4 and seed_fails else "bad %r %r %r %r %r" % (c1, c2, c3, c4, seed_fails))
shutil.rmtree(base, ignore_errors=True)
EOT
res=$(python3 -I $N/t.py) || { echo "stalekeep FAIL run"; exit 1; }
[ "$res" = "ok" ] || { echo "stalekeep FAIL ($res)"; exit 1; }
echo "stalekeep ok"
