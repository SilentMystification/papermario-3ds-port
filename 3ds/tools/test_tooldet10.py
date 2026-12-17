"""TOOLDET10: two bench.py fixes. (1) frozen() reads the log of the run's own shots (shot_path + ".log"), not another run's log.
(2) stored() keeps a base unless the caller writes the base (drop=True); cmp only reports a content key mismatch.

Run: python3 3ds/tools/test_tooldet10.py    (stdlib only). Prints "tooldet10 cases 4 bad <b>"; exit 1 when b > 0.
Fault: TOOLDET10_FAULT=1 makes case 1 read the wrong log (the lane log of another run), so case 1 fails.
"""
import os
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import bench  # noqa: E402

bad = 0


def check(name, ok):
    global bad
    if not ok:
        bad += 1
        print("FAIL %s" % name)


def shots_folder(root, n_shots):
    d = Path(root) / "shots" / "TOOLDET10"
    d.mkdir(parents=True, exist_ok=True)
    for i in range(n_shots):
        (d / ("%04d_1_2.ppm" % i)).write_bytes(b"P6")
    return d


def log_text(hashes):
    return "".join("#%d shot read dma q 0 retry 0 lost 0 draws 87 seq %d h %s zero 0\n" % (60 + 2 * i, 201 + i, h)
                   for i, h in enumerate(hashes))


with tempfile.TemporaryDirectory() as tmp:
    # case 1: the run's own log says frozen; a foreign lane log says not frozen. frozen() must read the own log.
    d = shots_folder(tmp, 6)
    own = Path(str(d) + ".log")
    own.write_text(log_text(["2e181830"] * 6), encoding="utf-8")
    foreign = Path(tmp) / "foreign_lane_log.txt"
    foreign.write_text(log_text(["20eac269", "2ed88d90", "25503f29", "48b4d18e", "7ceadb10", "41f871a5"]), encoding="utf-8")
    rec = {"shot_path": str(d), "log_path": str(foreign), "scene": "spot_mac01_det"}
    if os.environ.get("TOOLDET10_FAULT") == "1":
        rec = {"shot_path": str(Path(tmp) / "no_such_shots"), "log_path": str(foreign), "scene": "spot_mac01_det"}  # the wrong log
    check("case 1 frozen run is detected from its own log", bool(bench.frozen(rec)))

    # case 2: a moving run (six different hashes) is not frozen
    d2 = shots_folder(Path(tmp) / "moving", 6)
    Path(str(d2) + ".log").write_text(log_text(["20eac269", "2ed88d90", "25503f29", "48b4d18e", "7ceadb10", "41f871a5"]), encoding="utf-8")
    check("case 2 moving run is not frozen", not bench.frozen({"shot_path": str(d2), "scene": "spot_mac01_det"}))

    # case 3: stored() keeps a stored base whose content key differs (no drop); drop=True replaces it
    store = Path(tmp) / "store"
    bdir = store / "c0ffee" / "spot_mac01_det"
    bdir.mkdir(parents=True)
    (bdir / "0000_1_2.ppm").write_bytes(b"P6")
    (bdir / "meta.json").write_text('{"key": "OLDKEY"}', encoding="utf-8")
    real_root, real_key = bench.store_root, bench.shots_key
    bench.store_root = lambda: store
    bench.shots_key = lambda c, b: "NEWKEY"
    try:
        ok_keep = bench.stored("c0ffee", "spot_mac01_det")
        check("case 3 cmp path reports a key mismatch as not stored", ok_keep is False)
        check("case 3 cmp path keeps the stored base", (bdir / "0000_1_2.ppm").exists() and (bdir / "meta.json").exists())
        bench.stored("c0ffee", "spot_mac01_det", drop=True)
        check("case 4 base command replaces a stale base", not bdir.exists())
    finally:
        bench.store_root, bench.shots_key = real_root, real_key

print("tooldet10 cases 4 bad %d" % bad)
sys.exit(1 if bad else 0)
