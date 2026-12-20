#!/usr/bin/env python3
"""bench.py: named benchmarks, a run log, a per-window sample index and area queries for comparing profiling numbers between builds.
This is the entry point for every test and profiling run (it replaces the text test catalog).

  python 3ds/tools/bench.py list [--tag T]
  python 3ds/tools/bench.py show <bench>
  python 3ds/tools/bench.py run <bench> --row <row> --why "<text>" [--label L] [--build N] [--commit H] [--speed turbo|normal] [--lane L]
        azahar_pic, azahar_stream: needs --why. Writes the justification line to 3ds/logs/perf/status_<row>.txt,
        then starts the scenario through azt.ps1. azt.ps1 records the run itself (ingest-last), so run does not ingest.
        --lane L: test lane build build3ds/lane-L/pm_3ds.3dsx (azt.ps1 -Build L).
        "a,b,c" (AZT-4): a list of Azahar benches, one azt.ps1 list: one kept slot, warm restart between the runs.
        All benches of a list share one speed; --label applies to every run of the list.
        host_test: runs the command, ingests its output (metric rc = exit code).
        console_prof: prints the push command only. Run `ingest` on the log after the push.
  python 3ds/tools/bench.py ingest <log> --bench <bench> --host azahar|o3ds|n3ds|host [--build N] [--commit H] [--row R] [--label L] [--note N] [--device D]
        Parses the prof windows (prof_by_scene.py) and the log_metrics regexes of the bench. One run per scene.
        Build and commit come from the log's "build N git H" line when not given. Without that line, from
        3ds/logs/perf/pushed_builds.txt (last push at or before the log's write time). Else null with a warning.
  python 3ds/tools/bench.py ingest-last --log <log> --scenario <name> --row <row> --rc <n> [--label L] [--build N] [--commit H] [--shots DIR] [--warm 0|1]
        Called by azt.ps1 after each scenario start that wrote a log. A scenario with a bench records under that bench;
        any other scenario records as bench "adhoc:<scenario>".
  python 3ds/tools/bench.py build-at <commit> <bench> --row R [--why "<text>"] [--label L] [--dry-run]
        Azahar and console_prof benches. Builds <commit> as lane at_<short> (own volumes, build3ds/at_<short>/, the main folder is not changed).
        console_prof: pushes that 3dsx to the O3DS (PM_SRC3DSX) and ingests the live log (dirty false). --dry-run prints the commands only.
        runs the bench on that build, records the run with that commit and dirty false, then deletes the folder.
        The Azahar build copy is put back after the run. --why is optional: a line is written from the bench purpose.
  python 3ds/tools/bench.py base <bench>[,<bench>...] [--commit C] [--row R]
        Stored base shots (BASECACHE): the shots and log of an Azahar bench on the merge-base of HEAD with main (or C), in the
        shared store <main folder>/build3ds/basecache/<commit>/<bench>/. Stored: returns at once, no build, no run. Missing: one
        base build for all named benches (BASEBIN: from the store <main folder>/build3ds/basebin/, else built once as lane
        base_<short> and stored), runs the benches, stores the shots. The store keeps the last 5 commits (index.json).
        Cache safety: each stored base and each basebin entry holds its content key and file hashes; every use checks both.
  python 3ds/tools/bench.py base --adopt <row> --commit C --parent P
        BASEREUSE: at a merge of <row> into main (merge_row.sh): the cmp pass records of <row> give each bench a base at the merge
        commit C, a copy of the base at the parent P, when every check of base_adopt holds (else each refusal is printed). No build, no run.
  python 3ds/tools/bench.py base --prebuild [--commit C]
        BASEBIN: puts the base build of the merge-base (or C) into the basebin store. No Azahar run. MAINBIN runs it at each merge.
  python 3ds/tools/bench.py base --check [--cold] [--shots] [--commit C] [--row R]
        Cachecheck (cache safety rule 5): removes basebin entries whose key changed. --cold: rebuilds the entry of C (else a random
        entry) cold (PM_CACHE=off) and compares the 3dsx bytes. --shots: runs one random stored bench again and compares the shots.
  python 3ds/tools/bench.py base --fill [--row R]
        Stores the standard byte scenes (mdl5_iwa10_det, spot_mac01_det) of the main folder's build
        (build3ds/pm_3ds.3dsx, its header commit must be main HEAD). Run in the main folder after a merge. No build.
  python 3ds/tools/bench.py cmp <bench> --row R [--commit C]
        Compares the row's last shots of the bench with the stored base: byte-equal count, per shot diff pixel count and bounding
        box, one diff PNG per differing shot (build3ds/basecmp/<row>/<bench>/). Exit 0 when all shots are byte-equal, else 1.
        Reads only: no base store is missing -> run base first.
  python 3ds/tools/bench.py import-csv                     (docs/handoff/perf_history.csv rows as runs, tag legacy_import; rows already imported are skipped)
  python 3ds/tools/bench.py where --map <name> [area filters] [--chg]
        Per build (build, commit, date, host): windows, mean fps, ft_ms, nd_ms, lg_ms, gb_ms, delta against the first row.
  python 3ds/tools/bench.py spots [--map <name>] [area filters] [--top N]
        Distinct (map, entry, end x and z rounded to 10 units) spots with run and window counts.
  python 3ds/tools/bench.py compare <bench> <buildA> <buildB> [area filters]   (build = commit prefix or build number)
  python 3ds/tools/bench.py compare <bench> --last 2 [area filters]
  python 3ds/tools/bench.py trend <bench> [<metric>] [area filters]           (no metric: the prof_record.py trend layout, fps and ft)
  python 3ds/tools/bench.py check <run_id>                    (evaluate the gates of one run)
  python 3ds/tools/bench.py rebuild                           (drop and rebuild bench.db from runs.jsonl and bench_defs.json)
  python 3ds/tools/bench.py tour-report <run_id>              (one row per map of a tour ingest: ft_ms, wk, o34 and its share (o34 over the clean frames), gbi, draws, tris; ranked by ft_ms then o34)
  python 3ds/tools/bench.py tour-curate [run_id] [--slow-ms 33.3] [--top 20] [--per-area 1] [--dry-run]
        Writes 3ds/tours/curated.txt: one map per area (tour data: slowest by ft_ms then o34; else highest spot score, spots_report.txt), plus maps over --slow-ms (top --top). Fails when an area has no map.
        gen_tour_lists.py compiles it (tourlist=curated).
        A tour log (TOUR1 `prof f<n> w<n> tour <i>/<n> <map>:<entry>` lines) ingests as one run record per map: tour_idx and kind
        (map) in the window's extra_json; the bench tags tour_full, tour_curated or tour_battle are copied to the records.
        An `xfer <door|map> <from>-><to> ...` line (MAPX-1, pm_xfer.c) is stored in the run record's xfer list (kind xfer, xkind, from, to,
        and its fields as metrics), on the record of its target map in a tour, else on the first record.

Speed: every run record holds speed (turbo | normal | unknown) and frame_limit (percent, or null). azt.ps1 sets them for its start:
  -Speed, else -Turbo in the scenario's extra args (turbo), else normal. Old runs are "unknown" (not guessed). The bench default
  is "speed" in bench_defs.json. Queries take --speed turbo|normal|unknown|any. Default: the bench speed (where and spots: any).
  any prints one block per speed. Turbo and normal rows are never averaged together. A compare of two builds with different
  speed sets prints a WARNING line and no delta.
Area filters (where, spots, compare, trend): --map NAME --mode N --story N --battle N --entry N --x=LO..HI --y=LO..HI --z=LO..HI
  --device TEXT|any (run device substring, 131 or 170; default: the current device of the host, the old .131 runs are excluded).
  --host azahar|o3ds|n3ds|host --chg (include chg1 windows; default excluded). Use the = form for negative ranges (--x=-300..0).
  Position bounds filter on the window end position. Imported history rows have no window positions: a position filter drops them.

dirty (run record, true | false | null for old runs): true when git status shows a changed tracked file other than
3ds/src/map_restore_table.c and 3ds/logs/. Set at ingest time (the tree when the log is read). build-at records false.
Default: a bench with "default": false is listed after the others by list (absent = true).

Hosts: azahar, o3ds (Old 3DS, XL included; the old value o3dsxl is read as o3ds), n3ds, host (host tests).
Files: 3ds/tools/bench_defs.json (benches, tracked, hand edited). 3ds/logs/perf/runs.jsonl (one JSON line per run, append only,
the source of truth, tracked; each run holds its windows with map, area, mode, story, battle, entry, pos0, pos).
3ds/logs/perf/bench.db (SQLite index, untracked, rebuilt after every write: tables bench, build, run, metric, sample).
sample has one row per window (win "f<frame> w<size>"; ts is the run wall time; frame is the window frame number). A run with
a window count and no window records (imported history) gets one row with win "agg" and extra_json agg_windows = count.
Gate: {metric, op, value} or {metric, op, ref: baseline}. The baseline is the earliest run of the bench with that metric.
"""
import argparse, collections, concurrent.futures, csv, datetime, hashlib, io, json, os, re, shutil, sqlite3, struct, subprocess, sys, tarfile, time, uuid, zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import prof_by_scene as pb  # prof line parser, shared with prof_record.py
import basebin as bb  # BASEBIN: content-keyed store entries (plan_buildspeed.md "Cache safety")

REPO = HERE.parent.parent
DEFS = HERE / "bench_defs.json"
SCEN = HERE / "azt_scenarios.json"
BENCH_DIR = HERE / "bench.d"  # REGDIR2: one <row>.json per row, {"benches": [...]}, merged after DEFS
AZT_DIR = HERE / "azt.d"  # REGDIR2: one <row>.json per row, {"scenarios": [...]}, merged after SCEN
PERF = REPO / "3ds" / "logs" / "perf"
RUNS = Path(os.environ["PM_RUNS_FILE"]) if os.environ.get("PM_RUNS_FILE") else PERF / "runs.jsonl"  # PM_RUNS_FILE: a read-only query of another copy (slow)
DB = PERF / "bench.db"
PUSHED = PERF / "pushed_builds.txt"
CSV = REPO / "docs" / "handoff" / "perf_history.csv"
SHOTS = REPO / "build3ds" / "azt" / "shots"
OUT = REPO / "build3ds" / "bench"
HOSTS = ("azahar", "o3ds", "n3ds", "host")
HOST_ALIAS = {"o3dsxl": "o3ds"}
DEVICE = {"azahar": "azahar emulator on pc", "host": "host pc (docker)", "o3ds": "o3ds 192.168.1.170"}
# The O3DS XL at .131 was the console until 2026-11-05. Its runs keep this device string (never rewritten).
DEVICE_O3DS_OLD = "o3ds xl 192.168.1.131"
RENAME = {"fps": "fps", "ft": "ft_ms", "nd": "nd_ms", "lg": "lg_ms", "gb": "gb_ms", "dr": "draws", "tri": "tris"}
ORDER = ["fps", "ft_ms", "nd_ms", "lg_ms", "gb_ms", "draws", "tris", "windows"]
MET = ("fps", "ft_ms", "nd_ms", "lg_ms", "gb_ms")
SPEEDS = ("turbo", "normal", "unknown")
SPEED_CHOICES = SPEEDS + ("any",)
AREA = ("mode", "story", "battle", "entry")
SPOT_STEP = 10
OPS = {"==": lambda a, b: a == b, "!=": lambda a, b: a != b, "<": lambda a, b: a < b,
       "<=": lambda a, b: a <= b, ">": lambda a, b: a > b, ">=": lambda a, b: a >= b}
SCENE_KEY = re.compile(r"^(\S+) m(-?\d+) sp(-?\d+) b(-?\d+) e(-?\d+)$")
BUILD_LINE = re.compile(r"\bbuild (\d+)(?:-\S+)? git (\S+)")  # boot line (pm_main.c): "build 2175 git 19348de70 loglevel 3"; lane: "build 2175-UC1 git ..."
BUILD_H = REPO / "3ds" / "include" / "pm_build.h"  # written by build.sh for the last build (PM_BUILD_STR, PM_GIT_HASH)
HDR_BUILD = re.compile(r'#define PM_BUILD_STR "(\d+)')
HDR_GIT = re.compile(r'#define PM_GIT_HASH "(\S+)"')
PUSHED_LINE = re.compile(r"^(\d{4}-\d\d-\d\d \d\d:\d\d)\s.*?\bbuild (\d+)\s+git (\S+)")
SCHEMA = """
CREATE TABLE bench(name TEXT PRIMARY KEY, kind TEXT, purpose TEXT, defs_json TEXT);
CREATE TABLE build(build_no INTEGER, commit_hash TEXT, date TEXT);
CREATE TABLE note(refers_run_id INTEGER, kind TEXT, row TEXT, ts TEXT, reason TEXT, invalid INTEGER);
CREATE TABLE run_invalid(id INTEGER PRIMARY KEY, bench TEXT, build_no INTEGER, commit_hash TEXT, reason TEXT);
CREATE TABLE run(id INTEGER PRIMARY KEY, bench TEXT, kind TEXT, host TEXT, device TEXT, build_no INTEGER, commit_hash TEXT, date TEXT, ts TEXT,
  row TEXT, label TEXT, result TEXT, scene TEXT, log_path TEXT, shot_path TEXT, note TEXT, tags TEXT, x_range TEXT, y_range TEXT, z_range TEXT,
  speed TEXT, frame_limit REAL, dirty INTEGER, wide INTEGER, stereo INTEGER, fps_target INTEGER);
CREATE TABLE metric(run_id INTEGER, win TEXT, key TEXT, value REAL);
CREATE TABLE sample(run_id INTEGER, win TEXT, frame INTEGER, ts TEXT, build_no INTEGER, host TEXT, map TEXT, area TEXT, mode INTEGER,
  story INTEGER, battle INTEGER, entry INTEGER, chg INTEGER, x0 REAL, y0 REAL, z0 REAL, x REAL, y REAL, z REAL,
  fps REAL, ft_ms REAL, nd_ms REAL, lg_ms REAL, gb_ms REAL, extra_json TEXT, speed TEXT, frame_limit REAL,
  wide INTEGER, stereo INTEGER, fps_target INTEGER);
CREATE INDEX run_bench ON run(bench);
CREATE INDEX metric_run ON metric(run_id);
CREATE INDEX sample_run ON sample(run_id);
CREATE INDEX sample_map ON sample(map, entry);
"""


def now_iso():
    return datetime.datetime.now().isoformat(timespec="seconds")


def today():
    return datetime.date.today().isoformat()


def git_head():
    try:
        return subprocess.check_output(["git", "rev-parse", "--short", "HEAD"], cwd=REPO, text=True).strip()
    except Exception:
        return "?"


def git_dirty():
    """True when a tracked file has changes, except 3ds/logs/. None when git fails."""
    try:
        out = subprocess.check_output(["git", "status", "--porcelain"], cwd=REPO, text=True)
    except Exception:
        return None
    for ln in out.splitlines():
        if not ln.strip() or ln[:2] in ("??", "!!"):
            continue
        path = ln[3:].split(" -> ")[-1].strip().strip('"')
        if path.startswith("3ds/logs/"):
            continue
        return True
    return False


def md5_of(p):
    import hashlib
    return hashlib.md5(Path(p).read_bytes()).hexdigest()


def posix(p):
    s = str(p)
    return "/" + s[0].lower() + s[2:].replace("\\", "/") if len(s) > 2 and s[1] == ":" else s.replace("\\", "/")


def norm_host(h):
    return HOST_ALIAS.get(h or "", h or "")


def device_note(host):
    if host in DEVICE:
        return DEVICE[host]
    ip = (load_defs().get("consoles") or {}).get(host)
    return ("%s %s" % (host, ip)) if ip else (host or "")


def device_sql(f, alias):
    """SQL and args for the run device (alias = the run table alias in the query). f["device"]: --device TEXT, a substring
    of the device (131, 170), or "any" (no device filter). Else the current device of the host: with --host, that host's
    device; without --host, an o3ds run counts only on the current O3DS (the old O3DS XL .131 runs are another device)."""
    if f.get("device") == "any":
        return "1=1", []
    if f.get("device"):
        return "%s.device LIKE ?" % alias, ["%" + f["device"] + "%"]
    if f.get("host"):
        return "%s.device = ?" % alias, [device_note(f["host"])]
    return "(%s.host != 'o3ds' OR %s.device = ?)" % (alias, alias), [device_note("o3ds")]


def has_area(f):
    """True when f holds a filter other than the device (the query then reads the sample rows, see filtered_runs)."""
    return any(k not in ("device", "disp") for k in f)


def merged_entries(key, base_path, base_list, sub_dir):
    """REGDIR2: the entries of the main file (base_list), then the entries under key of every <row>.json in sub_dir, sorted by
    name. A name defined in two files is an error that names both files; nothing runs."""
    out = list(base_list)
    where = {}
    for e in base_list:
        where.setdefault(e["name"], base_path.name)
    if sub_dir.is_dir():
        for p in sorted(sub_dir.glob("*.json"), key=lambda x: x.name):
            for e in json.loads(p.read_text(encoding="utf-8"))[key]:
                if e["name"] in where:
                    raise SystemExit("%s name %s is defined in both %s and %s. Nothing was run." % (key, e["name"], where[e["name"]], p.name))
                where[e["name"]] = p.name
                out.append(e)
    return out


def load_defs():
    d = json.loads(DEFS.read_text(encoding="utf-8"))
    d["benches"] = merged_entries("benches", DEFS, d["benches"], BENCH_DIR)
    return d


def bench_def(name):
    for b in load_defs()["benches"]:
        if b["name"] == name:
            return b
    return None


def all_scenarios():
    return merged_entries("scenarios", SCEN, json.loads(SCEN.read_text(encoding="utf-8"))["scenarios"], AZT_DIR)


def scenario(name):
    for s in all_scenarios():
        if s["name"] == name:
            return s
    return None


NOTE_LOG = []  # read_runs: the correction records (no run_id, kind correction): notes, not runs (BF-2)
DUP_LOG = []  # read_runs: (line, file run_id, derived id, bench) of each record whose run_id was used before (rebuild prints them)


def read_runs():
    """The runs of runs.jsonl in file order. A record without run_id is not a run (correction notes: BF-2). A run_id that an
    earlier record already has gets the next free id above every id of the file (derived; the file is not changed): the first
    record keeps its id. rebuild prints each derived id."""
    DUP_LOG.clear()
    NOTE_LOG.clear()
    if not RUNS.exists():
        return []
    raw = []
    for no, x in enumerate(RUNS.read_text(encoding="utf-8").splitlines(), 1):
        if not x.strip():
            continue
        r = json.loads(x)
        if "run_id" not in r:
            NOTE_LOG.append(r)
            continue
        r["line"] = no
        raw.append(r)
    nxt = max((r["run_id"] for r in raw), default=0)
    seen = set()
    out = []
    for r in raw:
        if r["run_id"] in seen:
            nxt += 1
            DUP_LOG.append((r["line"], r["run_id"], nxt, r.get("bench")))
            r["run_id"] = nxt
        seen.add(r["run_id"])
        r["host"] = norm_host(r.get("host"))
        r.setdefault("device", "")
        r.setdefault("speed", "unknown")
        r.setdefault("frame_limit", None)
        out.append(r)
    return out


RUNS_LOCK_WAIT = 900  # TOOLB4: seconds a bench waits for runs.lock (main runs.jsonl is ~1.8 GB: one append takes minutes)


class runs_lock:
    """An OS file lock on build3ds/runs.lock of the main folder (shared by every worktree): held while the next run ids are read and
    the records appended, and while the DB is rebuilt, so two processes never get the same id. Waits up to RUNS_LOCK_WAIT s (one
    wait loop; a note is printed once after 120 s), then raises (nothing appended)."""
    def __enter__(self):
        lock = main_folder() / "build3ds" / "runs.lock"
        lock.parent.mkdir(parents=True, exist_ok=True)
        self.f = lock.open("a+b")
        t0 = time.time()
        t_end = t0 + RUNS_LOCK_WAIT
        noted = False
        while True:
            try:
                self.f.seek(0)
                if os.name == "nt":
                    import msvcrt
                    msvcrt.locking(self.f.fileno(), msvcrt.LK_NBLCK, 1)
                else:
                    import fcntl
                    fcntl.flock(self.f.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
                return self
            except OSError:
                if not noted and time.time() - t0 > 120:  # TOOLB4: printed once
                    print("runs.lock: held by another bench process for 120 s, waiting up to %d s" % RUNS_LOCK_WAIT, flush=True)
                    noted = True
                if time.time() > t_end:
                    self.f.close()
                    raise RuntimeError("runs.lock held for %d s by another bench process. Nothing was appended." % RUNS_LOCK_WAIT)
                time.sleep(0.1)

    def __exit__(self, *exc):
        try:
            self.f.seek(0)
            if os.name == "nt":
                import msvcrt
                msvcrt.locking(self.f.fileno(), msvcrt.LK_UNLCK, 1)
            else:
                import fcntl
                fcntl.flock(self.f.fileno(), fcntl.LOCK_UN)
        finally:
            self.f.close()


def append_runs(recs):
    """Appends recs under runs_lock. Run ids: the largest id of the file (derived ids counted) plus one, per record.
    Returns (ids, rebuild tuple)."""
    PERF.mkdir(parents=True, exist_ok=True)
    with runs_lock():
        n = max((r["run_id"] for r in read_runs()), default=0)
        for f in all_tree_runs_files():
            try:
                txt = f.read_text(encoding="utf-8")
            except OSError:  # BENCHPATH: a tree removed during the run (wt_gc)
                continue
            n = max([n] + [json.loads(x).get("run_id", 0) for x in txt.splitlines() if x.strip()])
        ids = []
        with RUNS.open("a", encoding="utf-8", newline="\n") as f:
            for r in recs:
                n += 1
                r["run_id"] = n
                ids.append(n)
                r["host"] = norm_host(r.get("host"))
                r["device"] = r.get("device") or device_note(r["host"])
                f.write(json.dumps(r, separators=(",", ":")) + "\n")
        info = rebuild_db()
    return ids, info


def scene_fields(scene):
    """Map and mode/story/battle/entry of a run's scene key (`<map> m<mode> sp<story> b<battle> e<entry>`). Other keys: map untagged."""
    m = SCENE_KEY.match(scene or "")
    if not m:
        return {"map": "untagged", "area": None, "mode": None, "story": None, "battle": None, "entry": None}
    return {"map": m.group(1), "area": None, "mode": int(m.group(2)), "story": int(m.group(3)), "battle": int(m.group(4)), "entry": int(m.group(5))}


def run_disp_tuple(r):
    d = r.get("disp") or {}
    return (d.get("wide"), d.get("stereo"), d.get("fps_target"))


CORE_KEYS = ("pmu_i", "pmu_d", "pmu_cyc", "pmu_stall", "lgms", "wwait", "ser", "stk", "ic1", "dc1", "cyc1", "kf",
             "bw", "fw", "aj", "au", "mx", "drain_dr", "drain_drw", "drain_wqf",
             "imiss", "drmiss", "istall", "dstall", "inst", "bmiss", "dwmiss", "devict", "lsufull", "sbdrain", "tlb", "extreq", "cyc",
             "c1_imiss", "c1_drmiss", "c1_istall", "c1_dstall", "c1_inst", "c1_bmiss", "c1_dwmiss", "c1_devict", "c1_lsufull", "c1_sbdrain", "c1_tlb", "c1_extreq", "c1_cyc")  # BENCHFIX: PMU and core2 values of a window (prof lines)


def window_extra(w):
    """extra_json of a window sample: wsize, tour_idx and kind for a tour window, and the PMU and core2 values (CORE_KEYS) of the window."""
    x = {"wsize": w.get("wsize")}
    if w.get("tour_idx") is not None:
        x["tour_idx"], x["kind"] = w["tour_idx"], w.get("kind", "map")
    m = w.get("m") or {}
    x.update({k: m[k] for k in CORE_KEYS if k in m})
    return x


def sample_rows(r):
    """Sample rows of one run record (the sample table, see the module docstring)."""
    rid, ts, bn, host = r["run_id"], r.get("ts"), r.get("build_no"), r.get("host")
    base = scene_fields(r.get("scene"))
    rows = []
    dsp = []
    for w in r.get("windows", []):
        f = {k: w.get(k) for k in ("map", "area", "mode", "story", "battle", "entry")}
        if w.get("map") is None:
            f = base
        p0 = w.get("pos0") or [None, None, None]
        p = w.get("pos") or [None, None, None]
        m = w.get("m", {})
        rows.append((rid, w["win"], w.get("frame"), ts, bn, host, f["map"], f["area"], f["mode"], f["story"], f["battle"], f["entry"],
                     1 if w.get("chg") else 0, p0[0], p0[1], p0[2], p[0], p[1], p[2],
                     m.get("fps"), m.get("ft_ms"), m.get("nd_ms"), m.get("lg_ms"), m.get("gb_ms"), json.dumps(window_extra(w))))
        dsp.append(tuple(w["disp"]) if w.get("disp") else run_disp_tuple(r))
    nw = int((r.get("run") or {}).get("windows") or 0)
    if not r.get("windows") and nw > 0:
        m = r.get("run", {})
        rows.append((rid, "agg", None, ts, bn, host, base["map"], base["area"], base["mode"], base["story"], base["battle"], base["entry"], 0,
                     None, None, None, None, None, None,
                     m.get("fps"), m.get("ft_ms"), m.get("nd_ms"), m.get("lg_ms"), m.get("gb_ms"), json.dumps({"agg_windows": nw})))
        dsp.append(run_disp_tuple(r))
    sp, fl = r.get("speed") or "unknown", r.get("frame_limit")
    return [x + (sp, fl) + d for x, d in zip(rows, dsp)]


def rebuild_db():
    defs = load_defs()
    PERF.mkdir(parents=True, exist_ok=True)
    if DB.exists():
        DB.unlink()
    con = sqlite3.connect(DB)
    con.executescript(SCHEMA)
    for b in defs["benches"]:
        con.execute("INSERT INTO bench VALUES (?,?,?,?)", (b["name"], b["kind"], b["purpose"], json.dumps(b, sort_keys=True)))
    runs = read_runs()
    bad = {n.get("refers_run_id"): n for n in NOTE_LOG if n.get("invalid")}
    for n in NOTE_LOG:
        con.execute("INSERT INTO note VALUES (?,?,?,?,?,?)", (n.get("refers_run_id"), n.get("kind"), n.get("row"), n.get("ts") or n.get("date"),
                                                             n.get("reason"), 1 if n.get("invalid") else 0))
    for r in [r for r in runs if r["run_id"] in bad]:
        n = bad[r["run_id"]]
        con.execute("INSERT INTO run_invalid VALUES (?,?,?,?,?)", (r["run_id"], r["bench"], r.get("build_no"), r.get("commit"), n.get("reason")))
    runs = [r for r in runs if r["run_id"] not in bad]  # an invalid run is in runs.jsonl and in run_invalid, not in the queries
    nm = ns = 0
    for r in runs:
        con.execute("INSERT INTO run VALUES (%s)" % ",".join("?" * 26),
                    (r["run_id"], r["bench"], r.get("kind"), r.get("host"), r.get("device", ""), r.get("build_no"), r.get("commit"), r.get("date"),
                     r.get("ts"), r.get("row"), r.get("label"), r.get("result"), r.get("scene", ""), r.get("log_path"), r.get("shot_path"),
                     r.get("note"), ",".join(r.get("tags", [])), r.get("x_range", ""), r.get("y_range", ""), r.get("z_range", ""),
                     r.get("speed") or "unknown", r.get("frame_limit"), r.get("dirty")) + run_disp_tuple(r))
        rows = [(r["run_id"], "run", k, float(v)) for k, v in r.get("run", {}).items()]
        for w in r.get("windows", []):
            rows += [(r["run_id"], w["win"], k, float(v)) for k, v in w["m"].items()]
        con.executemany("INSERT INTO metric VALUES (?,?,?,?)", rows)
        nm += len(rows)
        srows = sample_rows(r)
        con.executemany("INSERT INTO sample VALUES (%s)" % ",".join("?" * 30), srows)
        ns += len(srows)
    con.execute("INSERT INTO build SELECT MAX(build_no), commit_hash, MIN(date) FROM run GROUP BY commit_hash")
    con.commit()
    con.close()
    return len(defs["benches"]), len(runs), nm, ns


def open_db():
    if not DB.exists():
        rebuild_db()
    con = sqlite3.connect(DB)
    con.row_factory = sqlite3.Row
    if "fps_target" not in {x[1] for x in con.execute("PRAGMA table_info(sample)")}:
        con.close()
        rebuild_db()  # a DB from before the disp columns
        con = sqlite3.connect(DB)
        con.row_factory = sqlite3.Row
    return con


def mean_vals(vals):
    vals = [v for v in vals if v is not None]
    return sum(vals) / len(vals) if vals else None


def wmean(rows, k):
    """Mean of column k over sample rows. Each row counts n windows (an agg row counts its windows)."""
    num = den = 0.0
    for r in rows:
        v = r.get(k)
        if v is None:
            continue
        num += v * r["n"]
        den += r["n"]
    return num / den if den else None


def bench_runs(name, f=None):
    """Run-level records of one bench, in run order, filtered by the bench scene_match (when set)."""
    bd = bench_def(name) or {}
    sm = bd.get("scene_match")
    con = open_db()
    dsql, dargs = device_sql(f or {}, "r")
    rs = con.execute("SELECT r.id, r.date, r.commit_hash, r.build_no, r.scene, r.host, r.result, r.row, r.label, r.x_range, r.z_range, r.note, "
                     "r.speed, r.frame_limit, r.device, r.wide, r.stereo, r.fps_target, "
                     "m.key, m.value FROM run r LEFT JOIN metric m ON m.run_id = r.id AND m.win = 'run' WHERE r.bench = ? AND " + dsql
                     + " ORDER BY r.id, m.key", (name, *dargs)).fetchall()
    con.close()
    out = {}
    for x in rs:
        if sm and sm not in (x["scene"] or ""):
            continue
        d = out.setdefault(x["id"], {"id": x["id"], "date": x["date"], "commit": x["commit_hash"], "build_no": x["build_no"], "scene": x["scene"] or "",
                                     "host": x["host"], "result": x["result"], "row": x["row"], "label": x["label"] or "", "x_range": x["x_range"] or "",
                                     "z_range": x["z_range"] or "", "note": x["note"] or "", "m": {},
                                     "speed": x["speed"] or "unknown", "frame_limit": x["frame_limit"], "device": x["device"] or "",
                                     "disp": dmode(x["wide"], x["stereo"], x["fps_target"]), "rid": x["id"]})
        if x["key"] is not None:
            d["m"][x["key"]] = x["value"]
    return list(out.values())


def select_samples(con, f, bench=None):
    """Sample rows that pass the area filter f (see flt_of). Each row gets n, its window count."""
    wh, args = [], []
    if bench:
        wh.append("r.bench = ?")
        args.append(bench)
    if "map" in f:
        wh.append("s.map = ?")
        args.append(f["map"])
    for k in AREA:
        if k in f:
            wh.append("s.%s = ?" % k)
            args.append(f[k])
    for ax in ("x", "y", "z"):
        if ax in f:
            wh.append("s.%s BETWEEN ? AND ?" % ax)
            args += list(f[ax])
    if "host" in f:
        wh.append("s.host = ?")
        args.append(f["host"])
    dsql, dargs = device_sql(f, "r")
    wh.append(dsql)
    args += dargs
    if not f.get("chg"):
        wh.append("s.chg = 0")
    sql = ("SELECT s.run_id, s.win, s.ts, s.build_no, s.host, s.map, s.area, s.mode, s.story, s.battle, s.entry, s.chg, "
           "s.x0, s.y0, s.z0, s.x, s.y, s.z, s.fps, s.ft_ms, s.nd_ms, s.lg_ms, s.gb_ms, s.extra_json, s.speed, s.frame_limit, "
           "s.wide, s.stereo, s.fps_target, r.bench, r.date, r.commit_hash, r.scene FROM sample s JOIN run r ON r.id = s.run_id")
    if wh:
        sql += " WHERE " + " AND ".join(wh)
    out = []
    for x in con.execute(sql, args).fetchall():
        d = dict(x)
        d["n"] = json.loads(d.pop("extra_json") or "{}").get("agg_windows", 1)
        d["disp"] = dmode(d.pop("wide"), d.pop("stereo"), d.pop("fps_target"))
        d["rid"] = d["run_id"]
        out.append(d)
    return out


def filtered_runs(name, f):
    """Run records of one bench, built from the sample rows that pass f. Same shape as bench_runs()."""
    bd = bench_def(name) or {}
    sm = bd.get("scene_match")
    con = open_db()
    rows = select_samples(con, f, bench=name)
    info = {x["id"]: dict(x) for x in con.execute("SELECT id, date, commit_hash, build_no, scene, host, result, row, label, x_range, z_range, note, "
                                                  "speed, frame_limit, wide, stereo, fps_target "
                                                  "FROM run WHERE bench = ?", (name,))}
    con.close()
    by = collections.OrderedDict()
    for r in rows:
        by.setdefault(r["run_id"], []).append(r)
    out = []
    for rid in sorted(by):
        i = info.get(rid)
        if not i or (sm and sm not in (i["scene"] or "")):
            continue
        m = {k: v for k, v in ((k, wmean(by[rid], k)) for k in MET) if v is not None}
        m["windows"] = float(sum(r["n"] for r in by[rid]))
        out.append({"id": rid, "date": i["date"], "commit": i["commit_hash"], "build_no": i["build_no"], "scene": i["scene"] or "",
                    "host": i["host"], "result": i["result"], "row": i["row"], "label": i["label"] or "", "x_range": i["x_range"] or "",
                    "z_range": i["z_range"] or "", "note": i["note"] or "", "m": m,
                    "speed": i["speed"] or "unknown", "frame_limit": i["frame_limit"],
                    "disp": dmode(i["wide"], i["stereo"], i["fps_target"]), "rid": rid})
    return out


def baseline(runs, metric):
    for r in runs:
        if metric in r["m"]:
            return r["m"][metric]
    return None


def gate_lines(bd, runs, vals):
    """vals: metric -> value. Returns (ok, lines) for the gates of the bench."""
    ok_all, lines = True, []
    for g in bd.get("gates", []):
        v = vals.get(g["metric"])
        ref = "ref" in g
        want = baseline(runs, g["metric"]) if ref else g["value"]
        if v is None or want is None:
            ok_all = False
            lines.append("MISSING %s (no value or no baseline)" % g["metric"])
            continue
        ok = OPS[g["op"]](v, want)
        ok_all = ok_all and ok
        lines.append("%s %s %.4g %s %.4g%s" % ("PASS" if ok else "GATE FAIL", g["metric"], v, g["op"], want, " (baseline)" if ref else ""))
    return ok_all, lines


def log_metric_values(bd, text):
    out = {}
    for lm in (bd or {}).get("log_metrics", []):
        ms = re.findall(lm["regex"], text)
        if ms:
            v = ms[-1] if lm.get("pick", "last") == "last" else ms[0]
            if isinstance(v, tuple):
                v = v[0]
            out[lm["name"]] = float(v)
    return out


def win_metrics(w):
    m = {}
    for k, v in w.get("fields", {}).items():
        m[RENAME.get(k, k)] = v
    for k in ("fps", "ft", "nd", "lg", "gb"):
        if k in w:
            m[RENAME[k]] = w[k]
    return m


TOUR_TAGS = ("tour_full", "tour_curated", "tour_battle")  # bench tags copied to the run records of a tour ingest


def window_rec(w):
    """One window of a run record: the scene line (map, area, mode, story, battle, entry, pos0, pos) and the metrics.
    A tour window (TOUR1 label) also has tour_idx and kind (map, or battle for a `battle:<boss>` label)."""
    r = {"win": "f%d w%d" % (w["frame"], w.get("wsize", 0)), "frame": w["frame"], "wsize": w.get("wsize", 0), "chg": bool(w["chg"]),
         "map": w["map"], "area": w["area"], "mode": w["mode"], "story": w["story"], "battle": w["battle"], "entry": w["entry"],
         "pos0": list(w["pos0"]) if w["pos0"] else None, "pos": list(w["pos"]) if w["pos"] else None, "m": win_metrics(w),
         "disp": list(w["disp"]) if w.get("disp") else None}
    if "tour_idx" in w:  # BT1: a battle tour window label is `<i>/<n> battle:<boss>`, a map tour label `<i>/<n> <map>:<entry>`
        r["tour_idx"], r["kind"] = w["tour_idx"], "battle" if w.get("tour_label", "").startswith("battle:") else "map"
    return r


def pos_ranges(ws):
    ps = [q for w in ws for q in (w.get("pos0"), w.get("pos")) if q]
    if not ps:
        return "", "", ""

    def rng(i):
        return "%d..%d" % (min(p[i] for p in ps), max(p[i] for p in ps))
    return rng(0), rng(1), rng(2)


def make_run(bench, kind, host, build, commit, row, label, result, scene, log, shot, note, tags, run, windows, x="", z="", y="", device="", date=None,
             speed="unknown", frame_limit=None, dirty=None):
    host = norm_host(host)
    return {"bench": bench, "kind": kind, "host": host, "device": device or device_note(host), "build_no": build,
            "commit": commit, "date": date or today(), "ts": now_iso(), "row": row, "label": label, "result": result, "scene": scene,
            "log_path": log, "shot_path": shot, "note": note, "tags": tags, "x_range": x, "y_range": y, "z_range": z,
            "speed": speed, "frame_limit": frame_limit, "dirty": dirty, "run": run, "windows": windows}


DISP = re.compile(r"prof f(\d+) w\d+ at \S.* disp w([01]) s([01]) f(\d+)")  # scene line tail: " disp w<0|1> s<0|1> f<fps target>"


def parse_disp(text):
    """Display mode of each prof window of a log: {frame: (wide, stereo, fps_target)}. Old logs (no disp part) have no entry."""
    out = {}
    for ln in text.splitlines():
        m = DISP.search(ln)
        if m:
            out[int(m.group(1))] = (int(m.group(2)), int(m.group(3)), int(m.group(4)))
    return out


def dmode(wide, stereo, fps):
    """Display mode label: w1s0f30 (16:9 wide, stereo off, fps target 30). "-" is the null mode (old logs, no disp part)."""
    if wide is None or stereo is None or fps is None:
        return "-"
    return "w%ds%df%d" % (wide, stereo, fps)


def disp_arg(s):
    if not re.fullmatch(r"any|-|w[01]s[01]f\d+", s):
        raise argparse.ArgumentTypeError("--disp takes any, -, or w<0|1>s<0|1>f<fps>, e.g. w1s0f30 (got %s)" % s)
    return s


def disp_select(rows, f):
    """Rows of one display mode, never averaged across modes. --disp MODE picks it; any keeps all; default: the mode of the
    newest row (highest run id). Prints one line with the count of rows of other modes that the query drops."""
    want = f.get("disp")
    if want == "any" or not rows:
        return rows
    if not want:
        want = max(rows, key=lambda r: r["rid"])["disp"]
    kept = [r for r in rows if r["disp"] == want]
    if len(kept) < len(rows):
        print("disp %s: %d row(s) of other display modes dropped (--disp any keeps them)" % (want, len(rows) - len(kept)))
    return kept


def disp_label(rows):
    modes = sorted({r["disp"] for r in rows})
    return modes[0] if len(modes) == 1 else "mixed"


def log_build(text):
    m = BUILD_LINE.search(text)
    return (int(m.group(1)), m.group(2)) if m else (None, None)


def pushed_build(path):
    """Build and hash of the last push line at or before the log's write time (pushed_builds.txt)."""
    if not PUSHED.exists():
        return None, None
    t = datetime.datetime.fromtimestamp(Path(path).stat().st_mtime)
    best = (None, None)
    for ln in PUSHED.read_text(encoding="utf-8", errors="replace").splitlines():
        m = PUSHED_LINE.match(ln)
        if m and datetime.datetime.strptime(m.group(1), "%Y-%m-%d %H:%M") <= t:
            best = (int(m.group(2)), m.group(3))
    return best


def azahar_3dsx():
    """The 3dsx azt.ps1 ran: build3ds/lane-<PM_LANE>/pm_3ds.3dsx (azt.ps1 sets PM_LANE for a lane), else build3ds/pm_3ds.3dsx."""
    lane = os.environ.get("PM_LANE")
    return (REPO / "build3ds" / ("lane-" + lane) if lane else REPO / "build3ds") / "pm_3ds.3dsx"


def header_build():
    """Build and hash from 3ds/include/pm_build.h, valid for the 3dsx that ran only when the header is not newer than that 3dsx
    (build.sh writes the header first and the 3dsx last). (None, None) when the header or the 3dsx is missing, or the header is newer."""
    dx = azahar_3dsx()
    try:
        h = BUILD_H.read_text(encoding="utf-8")
    except OSError:
        h = ""
    bm, gm = HDR_BUILD.search(h), HDR_GIT.search(h)
    if not bm or not gm or not dx.exists():
        print("WARNING: no build header for %s (%s missing or 3dsx missing). build left null." % (dx, BUILD_H))
        return None, None
    if BUILD_H.stat().st_mtime > dx.stat().st_mtime:
        print("WARNING: %s is newer than %s (a later build that failed or is not the 3dsx that ran). build left null." % (BUILD_H, dx))
        return None, None
    return int(bm.group(1)), gm.group(1)


def resolve_build(path, text, build, commit, host="host"):
    """Build number and commit of a log. azahar: the arguments, the log's build line, then pm_build.h of the 3dsx that ran
    (never pushed_builds.txt, it lists console pushes only). Other hosts: the arguments, the log's build line, then
    pushed_builds.txt (last push at or before the log's write time), then git HEAD."""
    lb, lc = log_build(text)
    if host == "azahar":
        hb, hc = (None, None) if (lb is not None or build is not None) else header_build()
        b = build if build is not None else (lb if lb is not None else hb)
        c = commit or lc or hc or git_head()
        if b is None:
            print("WARNING: no build line in %s. build left null (pushed_builds.txt is not used for azahar)." % path)
        return b, c
    pbld, pc = (None, None) if (lb is not None or build is not None) else pushed_build(path)
    b = build if build is not None else (lb if lb is not None else pbld)
    c = commit or lc or pc or git_head()
    if b is None:
        print("WARNING: no build number in %s and none in %s. build left null." % (path, PUSHED.name))
    return b, c


XFER = re.compile(r"xfer (door|map) (\S+)->(\S+) f(\d+) max ([\d.]+) o34 (\d+) \| fade ([\d.]+) load ([\d.]+) rom (\d+)/(\d+) "
                  r"yay0 (\d+)/(\d+)/([\d.]+) inv (\d+) au ([\d.]+) init ([\d.]+)")
XFER2 = re.compile(r"xfer2 (door|map) n(\d+) \| dlc (\d+)/([\d.]+) mdl (\d+)/(\d+) ent (\d+) tex (\d+)/(\d+)/([\d.]+)")
XFER_KEYS = ("steps", "max_ms", "o34", "fade_ms", "load_ms", "rom_n", "rom_kb", "yay0_n", "yay0_kb", "yay0_ms", "inv_n", "au_ms", "init_ms")
XFER2_KEYS = ("seq", "dlc_n", "dlc_ms", "mdl_miss", "mdl_clr", "ent_n", "tex_n", "tex_kb", "tex_ms")


def parse_xfer(text):
    """MAPX-1: the xfer lines of a log (pm_xfer.c), one record per transition: kind xfer, xkind door or map, from, to, and the fields of the
    xfer line and of the xfer2 line after it as metrics."""
    out = []
    for line in text.splitlines():
        m = XFER.search(line)
        if m:
            g = m.groups()
            out.append({"kind": "xfer", "xkind": g[0], "from": g[1], "to": g[2], "m": {k: float(v) for k, v in zip(XFER_KEYS, g[3:])}})
            continue
        m = XFER2.search(line)
        if m and out and out[-1]["xkind"] == m.group(1) and "seq" not in out[-1]["m"]:
            out[-1]["m"].update({k: float(v) for k, v in zip(XFER2_KEYS, m.groups()[1:])})
    return out


def ingest_file(path, bench, host, build, commit, row, label, result="imported", note="", shot=None, tags=None, device="", kind=None,
                speed="unknown", frame_limit=None, dirty=None, warm=None, timing=None):
    p = Path(path)
    dirty = git_dirty() if dirty is None else dirty
    text = p.read_text(encoding="utf-8", errors="replace")
    wins = pb.parse_windows(str(p))
    dmap = parse_disp(text)
    for w in wins:
        w["disp"] = dmap.get(w["frame"])
    bd = bench_def(bench) or {}
    lm = log_metric_values(bd, text)
    kind = kind or bd.get("kind", "ingest")
    rel = posix(p.resolve().relative_to(REPO)) if REPO in p.resolve().parents else str(path)
    by = collections.OrderedDict()
    tour = any("tour_idx" in w for w in wins)  # a tour: one run record per window (per map), keyed by tour_idx
    for w in wins:
        if "fps" in w:
            by.setdefault(w.get("tour_idx") if tour else w["key"], []).append(w)
    dropped = sum(1 for w in wins if "fps" in w and w["chg"])
    if not by:
        by = {"": []}
    if tour:
        tags = tags or [t for t in bd.get("tags", []) if t in TOUR_TAGS]
    recs = []
    for gk, ws in by.items():
        scene = ws[0]["key"] if tour and ws else gk
        good = [w for w in ws if not w["chg"]]
        gm = [win_metrics(w) for w in good]
        keys = sorted({k for m in gm for k in m})
        run = {k: mean_vals([m[k] for m in gm if k in m]) for k in keys}
        run = {k: v for k, v in run.items() if v is not None}
        run["windows"] = float(len(good))
        run.update(lm)
        x, y, z = pos_ranges(good)
        rec = make_run(bench, kind, host, build, commit, row, label, result, scene, rel, shot, note, tags or [], run,
                       [window_rec(w) for w in ws], x, z, y=y, device=device, speed=speed, frame_limit=frame_limit, dirty=dirty)
        if warm is not None:  # AZT2: 1 the start restarted a kept Azahar, 0 cold (the azslot line of the start)
            rec["warm"] = int(warm)
        for k, v in (timing or {}).items():  # AZT10b-2: wall seconds, until seconds, end after the until line (from the run result)
            if v is not None: rec[k] = v
        dl = collections.Counter(tuple(w["disp"]) for w in (good or ws) if w.get("disp"))
        if dl:  # the run's display mode: the most common of its windows (old logs: none)
            wide, stereo, fps = dl.most_common(1)[0][0]
            rec["disp"] = {"wide": wide, "stereo": stereo, "fps_target": fps}
        recs.append(rec)
    xf = parse_xfer(text)
    for x in xf:  # MAPX-1: an xfer line goes to the record of its target map (a tour), else to the first record
        rec = next((r for r in recs if scene_fields(r.get("scene"))["map"] == x["to"].split(":")[0]), recs[0])
        rec.setdefault("xfer", []).append(x)
    ids, _ = append_runs(recs)
    if xf:
        print("  xfer lines %d: %s" % (len(xf), "; ".join("%s %s->%s max %s o34 %s" % (x["xkind"], x["from"], x["to"], x["m"].get("max_ms"), x["m"].get("o34")) for x in xf)))
    print("ingested %s: %d scene run(s), scene-change windows dropped %d, run ids %s, build %s, commit %s" % (
        path, len(recs), dropped, ",".join(str(i) for i in ids), build if build is not None else "-", commit))
    for r in recs:
        print("  scene %-30s windows %3d fps %s ft %s" % (r["scene"] or "-", int(r["run"]["windows"]),
              "%.1f" % r["run"]["fps"] if "fps" in r["run"] else "-", "%.1f" % r["run"]["ft_ms"] if "ft_ms" in r["run"] else "-"))
    return 0


def cmd_list(a):
    defs = load_defs()
    con = open_db()
    n = 0
    print("%-16s %-14s %5s %5s %-4s %s" % ("bench", "kind", "cap", "runs", "dflt", "purpose"))
    for b in sorted(defs["benches"], key=lambda x: x.get("default", True) is False):
        if a.tag and a.tag not in b.get("tags", []):
            continue
        runs = con.execute("SELECT COUNT(*) FROM run WHERE bench = ?", (b["name"],)).fetchone()[0]
        print("%-16s %-14s %5s %5d %-4s %s" % (b["name"], b["kind"], b["cap"], runs, "yes" if b.get("default", True) else "no", b["purpose"]))
        n += 1
    con.close()
    print("%d bench(es)" % n)
    return 0


def profile_name(bd):
    """The profile of a bench: its own "profile", else prof for console_prof, log for azahar_*, none otherwise."""
    if bd.get("profile"):
        name = bd["profile"]
    elif bd["kind"] == "console_prof":
        name = "prof"
    elif bd["kind"].startswith("azahar"):
        name = "log"
    else:
        name = "none"
    if name not in load_defs().get("profiles", {}):
        raise SystemExit("bench %s: profile %s is not in bench_defs.json profiles" % (bd["name"], name))
    return name


def profile_words(bd):
    """The profile switch words of a bench (bench_defs.json profiles), appended after the recipe on a push."""
    return load_defs()["profiles"][profile_name(bd)]


def push_cmd(bd):
    ip = load_defs()["consoles"][bd["host"]]
    parts = [load_defs()["push_base"], bd["recipe"], profile_words(bd)]
    return "PM_ROW=PUSH sh %s/3ds/push_3ds.sh --no-build --ip %s %s" % (posix(REPO), ip, " ".join(p for p in parts if p))


def cmd_show(a):
    bd = bench_def(a.bench)
    if not bd:
        print("no bench named %s. See: bench.py list" % a.bench)
        return 4
    print("%s (%s)" % (bd["name"], bd["kind"]))
    print("purpose: %s" % bd["purpose"])
    print("cap: %s s   until: %s" % (bd["cap"], bd.get("until", "-")))
    print("speed: %s (bench default; run --speed turbo|normal)" % bd.get("speed", "normal"))
    if bd["kind"].startswith("azahar"):
        s = scenario(bd["scenario"])
        tryf = " -Try" if s and s["status"] == "unverified" else ""
        print("recipe: scenario %s (status %s)" % (bd["scenario"], s["status"] if s else "MISSING"))
        print("run: python 3ds/tools/bench.py run %s --row <row> --why \"<text>\"" % bd["name"])
        print("     (azt.ps1 %s -Row <row>%s)" % (bd["scenario"], tryf))
        print("build-at: python 3ds/tools/bench.py build-at <commit> %s --row <row>" % bd["name"])
    elif bd["kind"] == "host_test":
        print("command: %s" % bd["command"])
    else:
        print("recipe: %s" % bd["recipe"])
        print("push: %s" % push_cmd(bd))
    for g in bd.get("gates", []):
        print("gate: %s %s %s" % (g["metric"], g["op"], "baseline" if "ref" in g else g["value"]))
    for m in bd.get("log_metrics", []):
        print("log metric: %s  /%s/" % (m["name"], m["regex"]))
    runs = bench_runs(bd["name"], {"device": "any"})
    counts = collections.Counter((r.get("device") or "", r.get("host")) for r in runs)
    for (dev, h), n in sorted(counts.items()):
        print("device: %s, %d runs%s" % (dev or "(none)", n, "" if dev == device_note(h) else " (other device: not in default queries, --device picks it)"))
    print("last runs (%d total, scene filter %s):" % (len(runs), bd.get("scene_match") or "none"))
    print("  %-4s %-10s %-10s %-8s %-26s %-8s %6s %6s %s" % ("id", "date", "commit", "speed", "scene", "result", "fps", "ft", "label"))
    for r in runs[-5:]:
        print("  %-4d %-10s %-10s %-8s %-26s %-8s %6s %6s %s" % (r["id"], r["date"], r["commit"] or "-", r["speed"], r["scene"][:26] or "-", (r["result"] or "-")[:8],
              "%.1f" % r["m"]["fps"] if "fps" in r["m"] else "-", "%.1f" % r["m"]["ft_ms"] if "ft_ms" in r["m"] else "-", r["label"][:60]))
    return 0


def measures(bd):
    """What a run of this bench measures (status line): its log metrics and gates, else the picture."""
    return list(dict.fromkeys([m["name"] for m in bd.get("log_metrics", [])] + [g["metric"] for g in bd.get("gates", [])])) or ["picture"]


def lane_problem(lane):
    """AZT-4: "" when --lane is absent or build3ds/lane-<lane>/pm_3ds.3dsx exists, else the reason (nothing runs)."""
    if not lane:
        return ""
    if not re.fullmatch(r"[A-Za-z0-9_]+", lane):
        return "--lane %r is not a lane name (letters, digits, _)" % lane
    if not (REPO / "build3ds" / ("lane-" + lane) / "pm_3ds.3dsx").exists():
        return "build3ds/lane-%s/pm_3ds.3dsx is missing. Build the lane first" % lane
    return ""


def build_stale(lane):
    """TOOLB1: "" when the lane's build_key.txt (written by build.sh) holds the key of the current tree, else the reason.
    The key comes from build.sh itself (PM_KEY_ONLY=1, the same key_now the build uses), so a run cannot be bound to an old build."""
    out = REPO / "build3ds" / ("lane-" + lane if lane else "")
    kf = out / "build_key.txt"
    want = kf.read_text(encoding="utf-8").strip() if kf.exists() else ""
    env = dict(os.environ, PM_KEY_ONLY="1", PM_LANE=lane or "")
    r = subprocess.run([shutil.which("sh") or "sh", "3ds/build.sh"], cwd=REPO, env=env, capture_output=True, text=True)
    lines = r.stdout.strip().splitlines()
    now = lines[-1].strip() if lines else ""
    rebuild = ("PM_LANE=%s sh 3ds/build.sh" % lane) if lane else "sh 3ds/build.sh"
    if not now:
        return "could not compute the tree key (build.sh exit %d). Run %s, then rerun" % (r.returncode, rebuild)
    if want == now:
        return ""
    return "STALE BUILD: %s was built from other sources (key %s, tree %s). Run %s, then rerun" % (
        kf.relative_to(REPO).as_posix() if kf.exists() else out.relative_to(REPO).as_posix() + "/build_key.txt missing",
        want[:12] or "none", now[:12], rebuild)


def default_lane(lane):
    """BENCHFIX: the lane of an Azahar run that names none. In a worktree (build3ds/wt/<row>) that is PM_LANE, else the worktree's
    branch (its lane build3ds/lane-<branch>/pm_3ds.3dsx); in the main folder PM_LANE, else "" (the main build). Set on a.lane before lane_problem."""
    if lane:
        return lane
    if os.environ.get("PM_LANE"):
        return os.environ["PM_LANE"]
    if REPO.parent.name == "wt" and REPO.parent.parent.name == "build3ds":
        return subprocess.run(["git", "rev-parse", "--abbrev-ref", "HEAD"], cwd=REPO, capture_output=True, text=True).stdout.strip()
    return ""


def linux_azt():
    """BENCHLX: True on a Linux host without powershell: the Azahar runs go through 3ds/run_azahar.sh (flatpak Azahar) instead of azt.ps1."""
    return sys.platform.startswith("linux") and not shutil.which("powershell") and not shutil.which("pwsh")


LINUX_EXTRA_NOTE = {"-NoWarm": "every Linux start is a cold start (one Azahar per run): -NoWarm is the normal case"}


def linux_azt_args(s, speed):
    """BENCHLX: run_azahar.sh arguments for scenario s and its extra args, or (None, message) when an extra arg has no run_azahar.sh switch.
    -Turbo maps to -F (frame_limit 1000, vsync off; -TurboLimit N sets PM_FL). Every other run_azahar.ps1 flag is refused by name."""
    extra = [str(x) for x in (s.get("extra") or [])]
    envx, i, turbo = {}, 0, False
    while i < len(extra):
        x = extra[i]
        if x == "-Turbo":
            turbo = True
        elif x == "-TurboLimit" and i + 1 < len(extra):
            envx["PM_FL"] = extra[i + 1]
            i += 1
        elif x in LINUX_EXTRA_NOTE:
            print("note: %s: %s" % (x, LINUX_EXTRA_NOTE[x]))
        elif x.startswith("-"):
            return None, "UNSUPPORTED on Linux: scenario %s has the run_azahar.ps1 flag %s (run_azahar.sh does not port it). Nothing was run." % (s["name"], x)
        else:
            return None, "UNSUPPORTED on Linux: scenario %s has the extra argument %s that follows no known flag. Nothing was run." % (s["name"], x)
        i += 1
    if speed == "normal" and turbo:
        return None, "SPEED CONFLICT: scenario %s has -Turbo in its extra args, speed normal was asked. Nothing was run." % s["name"]
    dbg = str(s.get("debug", ""))
    if os.environ.get("PM_DEBUG_ADD"):
        dbg = os.environ["PM_DEBUG_ADD"] + " " + dbg
    a = ["-d", dbg, "-u", str(s["until"]), "-t", str(int(s.get("cap") or 90))]
    if turbo or speed == "turbo":
        a.append("-F")
    return (a, envx), ""


def linux_azt_checks(s, text):
    """BENCHLX: the expected_events of azt.ps1 Show-Checks on the log text: 0 pass, 1 fail. Prints one PASS or FAIL line per event."""
    fails = 0
    lines = text.split("\n")
    if "[CRASH]" in text:
        print("FAIL  crash: a [CRASH] line is in the log.")
        fails += 1
    for ev in s.get("expected_events", []):
        hits = [l for l in lines if re.search(ev["regex"], l)]
        if not hits:
            print("FAIL  %s: no line matches /%s/" % (ev["name"], ev["regex"]))
            fails += 1
            continue
        hit = hits[-1] if ev.get("pick") == "last" else hits[0]
        if "max" in ev or "min" in ev:
            m = re.search(ev["regex"], hit)
            if not m or not m.groups():
                print("FAIL  %s: regex has no capture group 1 for the gate" % ev["name"])
                fails += 1
                continue
            v = float(m.group(1))
            if "max" in ev and v > float(ev["max"]) or "min" in ev and v < float(ev["min"]):
                print("FAIL  %s: %s is outside the limits: %s" % (ev["name"], v, hit.strip()))
                fails += 1
                continue
        print("PASS  %s: %s" % (ev["name"], hit.strip()))
    return 1 if fails else 0


def linux_azt_run(names, row, lane, speed, env):
    """BENCHLX: Linux port of azt.ps1 for run, list and base: per scenario one run_azahar.sh start (a fresh flatpak Azahar), then the
    log checks, the shot archive build3ds/azt/shots/<scenario>/<build>, the log copy build3ds/azt/logs/<scenario>.txt and bench.py
    ingest-last (as azt.ps1 Exit-Run). Slot 1 only. Every start is cold, but all starts of a lane are alike, so each record is
    written warm=1: the base rule (two byte-equal warm runs) then compares two equal starts. Returns the last rc (0 pass)."""
    outdir = REPO / "build3ds" / ("lane-" + lane if lane else "")
    build_name = lane or "main"
    x = outdir / "pm_3ds.3dsx"
    rc_all = 0
    want = None  # BASESLOT: the slot of the first start of this list; the later starts ask for it (one kept slot per list)
    for name in names:
        s = scenario(name)
        got, msg = linux_azt_args(s, speed)
        if got is None:
            print(msg)
            return 5
        if not x.exists():
            print("BUILD: %s is missing. Build first. Nothing was run." % x)
            return 5
    for name in names:
        s = scenario(name)
        (rargs, envx), _ = linux_azt_args(s, speed)
        slot = outdir / ("run%d" % os.getpid()) # AZSLOT: one folder per start, so two benches of a lane never share one
        shutil.rmtree(slot, ignore_errors=True)
        slot.mkdir(parents=True, exist_ok=True)
        log = slot / "last_log.txt"
        renv = dict(env, PM_ROW=row, **envx)
        if lane:
            renv["PM_LANE"] = lane
        else:
            renv.pop("PM_LANE", None)
        if want:
            renv["PM_AZ_WANT_SLOT"] = want  # BASESLOT
        r = subprocess.run(["sh", "3ds/run_azahar.sh", "-x", str(x), "-o", str(log)] + rargs, cwd=REPO, env=renv, capture_output=True, text=True)
        out = r.stdout + r.stderr
        # BASESLOT: the slot of the start is known only from run_azahar.sh ("Azahar slot N taken."). Its folder name carries it
        # (run<pid>_slot<N>), so the record log path names the slot and base_run compares the slots of two runs.
        mslot = re.search(r"Azahar slot (\d+) taken\.", out)
        if mslot:
            named = outdir / ("run%d_slot%s" % (os.getpid(), mslot.group(1)))
            shutil.rmtree(named, ignore_errors=True)
            slot.rename(named)
            slot = named
            log = slot / "last_log.txt"
            want = mslot.group(1)  # BASESLOT
        OUT.mkdir(parents=True, exist_ok=True)
        (OUT / ("azahar_%s.txt" % name)).write_text(out, encoding="utf-8")
        print("\n".join(out.splitlines()[-12:]))
        rc = r.returncode
        text = log.read_text(encoding="utf-8", errors="replace") if log.exists() else ""
        arch = REPO / "build3ds" / "azt" / "shots" / name / build_name
        shutil.rmtree(arch, ignore_errors=True)
        shots = slot / "shots"
        full = []
        if shots.is_dir():
            for f in sorted(shots.iterdir()):
                if f.is_file() and (not re.match(r"\d{4}_", f.name) or f.stat().st_size == 288015):
                    full.append(f)
        if full:
            arch.mkdir(parents=True, exist_ok=True)
            for f in full:
                shutil.copy2(f, arch)
        logged = len(set(re.findall(r"shot \d+ frame \d+", text)))
        top = [f for f in full if re.match(r"\d{4}_", f.name)]
        if logged > len(top):
            print("SCENARIO FAILED: SHOT COPY FAILED: %d shots logged, %d full files. Not a pass." % (logged, len(top)))
            rc = 1
        if rc == 9:
            print("BUDGET: row %s has no starts left. Nothing more was run." % row)
            return 9
        mw = re.search(r"stopped after (\d+) s: (.*?) \(run ms", out)
        reason = mw.group(2) if mw else ""
        if rc == 0:
            if not reason.startswith("matched"):
                print("SCENARIO FAILED: the run ended: %s" % (reason or "no stop line"))
                rc = 6 if "silent" in reason else (2 if "no game log" in reason else 1)
            else:
                rc = linux_azt_checks(s, text)
        elif rc != 0:
            print("SCENARIO FAILED: run_azahar.sh rc %d" % rc)
        ld = REPO / "build3ds" / "azt" / "logs"
        ld.mkdir(parents=True, exist_ok=True)
        if log.exists():
            shutil.copy2(log, ld / (name + ".txt"))
        keep_stale_run(slot, text, row, name)  # BASE3: before the ingest and the cleanup remove the run folder
        print("SHOTS: %d from this run" % len(full))
        ia = [sys.executable, str(HERE / "bench.py"), "ingest-last", "--log", str(log), "--scenario", name, "--row", row, "--rc", str(rc),
              "--shots", str(arch), "--speed", "turbo" if "-F" in rargs else "normal", "--warm", "1"]
        if env.get("PM_BENCH_LABEL"):
            ia += ["--label", env["PM_BENCH_LABEL"]]
        if env.get("PM_BENCH_BUILD"):
            ia += ["--build", env["PM_BENCH_BUILD"]]
        if env.get("PM_BENCH_COMMIT"):
            ia += ["--commit", env["PM_BENCH_COMMIT"]]
        if "-F" in rargs:
            ia += ["--frame-limit", str(envx.get("PM_FL", 1000))]
        if mw:
            ia += ["--wall-s", mw.group(1)]
        ir = subprocess.run(ia, cwd=REPO, env=renv)
        if ir.returncode != 0:
            print("BENCH: run not recorded (bench.py exit %d)" % ir.returncode)
        shutil.rmtree(slot, ignore_errors=True)
        rc_all = rc
    return rc_all


def run_azahar_list(a):
    """AZT-4: "a,b,c" runs those Azahar benches as one azt.ps1 list: the scenarios go one after the other on one kept slot,
    with a warm restart between them. Every bench needs an Azahar kind and a scenario, and all share one speed. --label
    applies to every run of the list (without it, each run is labelled by its scenario). Nothing runs when a check fails."""
    names = [n.strip() for n in a.bench.split(",") if n.strip()]
    bds = []
    for n in names:
        bd = bench_def(n)
        if not bd:
            print("no bench named %s. See: bench.py list. Nothing was run." % n)
            return 4
        if not bd["kind"].startswith("azahar") or not bd.get("scenario"):
            print("bench %s is %s with no scenario: a list takes Azahar benches only. Nothing was run." % (n, bd["kind"]))
            return 5
        if not scenario(bd["scenario"]):
            print("scenario %s of bench %s is not in azt_scenarios.json. Nothing was run." % (bd["scenario"], n))
            return 5
        bds.append(bd)
    if not a.why:
        print("run needs --why \"<text>\": the justification lines are written before the start. Nothing was run.")
        return 5
    speeds = {a.speed or bd.get("speed", "normal") for bd in bds}
    if len(speeds) > 1:
        print("the benches of a list must share one speed (%s): split the list, or pass --speed. Nothing was run." % ", ".join(sorted(speeds)))
        return 5
    speed = speeds.pop()
    a.lane = default_lane(a.lane)
    if lane_problem(a.lane):
        print("%s. Nothing was run." % lane_problem(a.lane))
        return 5
    stale = "" if os.environ.get("PM_BASE_SNAP") or a.build is not None else build_stale(a.lane)
    if stale:
        print("%s. Nothing was run." % stale)
        return 5
    scs = [scenario(bd["scenario"]) for bd in bds]
    PERF.mkdir(parents=True, exist_ok=True)
    with (PERF / ("status_%s.txt" % a.row)).open("a", encoding="utf-8", newline="\n") as f:
        for bd, s in zip(bds, scs):
            f.write("%s %s scenario %s: measures %s; path azt.ps1 list -> run_azahar.ps1 (kept slot, warm restart); speed %s; lane %s; why %s\n"
                    % (now_iso(), bd["name"], s["name"], ", ".join(measures(bd)), speed, a.lane or "main", a.why))
    env = dict(os.environ, PM_ROW=a.row)
    for k in ("PM_BENCH_LABEL", "PM_BENCH_BUILD", "PM_BENCH_COMMIT", "PM_BENCH_NAMES"):
        env.pop(k, None)
    env["PM_BENCH_NAMES"] = ",".join(names)  # TOOLB5: ingest-last records each run under the bench of this list
    if a.label:
        env["PM_BENCH_LABEL"] = a.label
    if a.build is not None:
        env["PM_BENCH_BUILD"] = str(a.build)
    if a.commit:
        env["PM_BENCH_COMMIT"] = a.commit
    cmd = ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(REPO / "3ds" / "tools" / "azt.ps1"),
           ",".join(s["name"] for s in scs), "-Row", a.row, "-Speed", speed]
    if a.lane:
        cmd += ["-Build", a.lane]
    if any(s["status"] == "unverified" for s in scs):
        cmd.append("-Try")
    print("list of %d benches on one kept slot: %s" % (len(bds), ", ".join(names)))
    if linux_azt():
        rc = linux_azt_run([s["name"] for s in scs], a.row, a.lane, speed, env)  # BENCHLX
        print("list: run_azahar.sh path, rc %d." % rc)
        return rc
    queue_line()
    rc = subprocess.run(cmd, cwd=REPO, env=env).returncode
    print("list: azt.ps1 exit %d. azt.ps1 wrote each run record (ingest-last) to 3ds/logs/perf/runs.jsonl; its LIST lines give the wall times." % rc)
    return rc


def queue_line():
    """AZT11-3: the one summary line of the Azahar run queue (azt.ps1 -Queue), printed on every start."""
    try:
        # AZHANG: a child that never exits keeps the pipe open; kill() then never returns on Windows. Wait 60 s, kill, and do not wait again.
        p = subprocess.Popen(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(REPO / "3ds" / "tools" / "azt.ps1"), "-Queue"],
                             cwd=REPO, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
        try:
            out = p.communicate(timeout=60)[0]
        except subprocess.TimeoutExpired:
            p.kill()
            print("QUEUE: no summary in 60 s (azt.ps1 -Queue killed)")
            return
        first = [l for l in out.splitlines() if l.startswith("QUEUE:")]
        print(first[0] if first else "QUEUE: no summary from azt.ps1 -Queue")
    except (OSError, subprocess.SubprocessError) as e:
        print("QUEUE: summary failed (%s)" % e)


def main_folder():
    """The main checkout (parent of the git common dir): the Azahar slot pool and pool.log live there for every worktree."""
    try:
        gcd = subprocess.run(["git", "-C", str(REPO), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                             capture_output=True, text=True, timeout=20).stdout.strip()
        if gcd:
            return Path(gcd).parent
    except (OSError, subprocess.SubprocessError):
        pass
    return REPO


def all_tree_runs_files():
    """runs.jsonl of the main folder and of every worktree (each tree appends to its own copy until a merge)."""
    files = [main_folder() / "3ds" / "logs" / "perf" / "runs.jsonl"]
    try:
        out = subprocess.run(["git", "-C", str(REPO), "worktree", "list", "--porcelain"], capture_output=True, text=True, timeout=20).stdout
        for ln in out.splitlines():
            if ln.startswith("worktree "):
                files.append(Path(ln[9:].strip()) / "3ds" / "logs" / "perf" / "runs.jsonl")
    except (OSError, subprocess.SubprocessError):
        pass
    seen, uniq = set(), []
    for f in files:
        k = str(f.resolve()).lower()
        if k not in seen and f.exists():
            seen.add(k)
            uniq.append(f)
    return uniq


def qstats(vals):
    v = sorted(x for x in vals if x is not None)
    if not v:
        return "n 0"
    p90 = v[min(len(v) - 1, int(round(0.9 * (len(v) - 1))))]
    return "n %d median %.1f p90 %.1f max %.1f sum %.0f" % (len(v), v[len(v) // 2], p90, v[-1], sum(v))


def cmd_azstat(a):
    """AZT12: Azahar test throughput since --since (default today): runs of every tree's runs.jsonl (azahar host, one record per
    start: a tour start writes several records with the same ts and log), cold and warm, queue wait_s, boot_s, until_s, wall_s;
    then the slot pool events of build3ds/azslots/pool.log (cold starts by reason, kills by reason, warm restarts, stale boots)."""
    since = a.since or datetime.date.today().isoformat()
    runs = {}
    for f in all_tree_runs_files():
        try:
            txt = f.read_text(encoding="utf-8", errors="replace")
        except OSError:  # BENCHPATH: a tree removed during the read (wt_gc)
            continue
        for x in txt.splitlines():
            if not x.strip():
                continue
            try:
                r = json.loads(x)
            except ValueError:
                continue
            if "run_id" not in r or norm_host(r.get("host")) != "azahar" or str(r.get("ts", "")) < since:
                continue
            if a.row and str(r.get("row", "")).lower() != a.row.lower():
                continue
            runs.setdefault((r.get("ts"), r.get("log_path"), r.get("row"), r.get("label")), r)  # the same start in two trees (merged copy) or a tour's records
    rs = list(runs.values())
    print("azstat since %s%s: %d Azahar starts (runs.jsonl of %d trees)" % (since, " row " + a.row if a.row else "", len(rs), len(all_tree_runs_files())))
    warm = sum(1 for r in rs if r.get("warm") == 1)
    cold = sum(1 for r in rs if r.get("warm") == 0)
    print("  warm %d, cold %d, unknown %d" % (warm, cold, len(rs) - warm - cold))
    for k in ("wait_s", "boot_s", "until_s", "wall_s"):
        print("  %-8s %s" % (k, qstats([r.get(k, (r.get("timing") or {}).get(k)) for r in rs])))
    for kind, wv in (("warm", 1), ("cold", 0)):
        print("  boot_s %-4s %s" % (kind, qstats([r.get("boot_s") for r in rs if r.get("warm") == wv])))
    pl = main_folder() / "build3ds" / "azslots" / "pool.log"
    tree = (os.sep + "wt" + os.sep + a.row.lower()) if a.row else ""  # --row: pool.log lines of the worktree build3ds/wt/<row>
    if not pl.exists():
        print("no pool.log at %s" % pl)
        return 0
    ev = collections.Counter()
    for ln in pl.read_text(encoding="utf-8", errors="replace").splitlines():
        if ln[:19] < since or (tree and tree not in ln.lower()):
            continue
        m = re.match(r"^\S+ .*? slot\d+ pid \S+ -> \S+ (.*)$", ln)
        if not m:
            continue
        t = m.group(1)
        if t.startswith("start cold:"):
            ev["cold start: " + t[11:].strip()] += 1
        elif t.startswith("kill "):
            ev["kill: " + t[5:].strip()] += 1
        elif t.startswith("warm restart") or t.startswith("warm restart,"):
            ev["warm restart ok"] += 1
        elif t.startswith("warm wait") and "nonce none" in t:
            ev["warm restart try without boot"] += 1
        elif t.startswith("warm wait") and "boot no" in t:  # AZT13: no BootGame line after the key (the key did not arrive)
            ev["warm restart key not taken"] += 1
        elif t.startswith("warm wait") and "log rotated no" in t:  # AZT13: booted, but the game did not rotate its log
            ev["warm restart booted, no game log"] += 1
        elif t.startswith("warm age wait"):
            ev["warm age wait"] += 1
        elif t.startswith("stale "):
            ev["stale run booted"] += 1
        elif t.startswith("close "):
            ev["close kept (cap or GPU retry)"] += 1
        elif t.startswith("exit "):
            ev["Azahar exit or crash"] += 1
    print("pool.log events since %s:" % since)
    for k, n in sorted(ev.items(), key=lambda kv: (-kv[1], kv[0])):
        print("  %5d  %s" % (n, k))
    return 0


def cmd_slow(a):
    """AZT11-5: scenarios whose measured until (median of the recorded runs) is above --min s, with the until line and its frame.
    broken = runs that reached the cap without the until line (rc 10). Read-only."""
    rows = read_runs()
    seen = collections.OrderedDict()
    for r in rows:
        b = r.get("bench") or "adhoc"
        seen.setdefault(b, {"u": [], "w": [], "broken": 0})
        if r.get("result") == "broken":
            seen[b]["broken"] += 1
        t = r.get("timing") or {}
        u = r.get("until_s", t.get("until_s"))  # the record carries until_s and wall_s at top level (ingest-last), older ones in timing
        w = r.get("wall_s", t.get("wall_s"))
        if u is not None:
            seen[b]["u"].append(float(u))
        if w is not None:
            seen[b]["w"].append(float(w))
    print("%-28s %-22s %5s %8s %8s %7s  %s" % ("bench", "scenario", "runs", "until_s", "wall_s", "broken", "until line (frame)"))
    for b, v in seen.items():
        if not v["u"]:
            continue
        bd = bench_def(b) if b != "adhoc" else None
        sc = scenario(bd["scenario"]) if bd and bd.get("scenario") else None
        until = (sc or {}).get("until", "")
        mu = sorted(v["u"])[len(v["u"]) // 2] if v["u"] else None
        if mu is not None and mu <= a.min:
            continue
        fm = re.search(r"frame (\d+)", until)
        print("%-28s %-22s %5d %8s %8s %7d  %s (%s)" % (b, (sc or {}).get("name", "-")[:22], len(v["u"]), "%.1f" % mu if mu is not None else "-",
              "%.1f" % sorted(v["w"])[len(v["w"]) // 2] if v["w"] else "-", v["broken"], until or "-", fm.group(1) if fm else "-"))


def cmd_run(a):  # TOOLDET7: a single azahar run whose new shot record is frozen or zero is a tool fault: up to 3 starts in total
    bd = None if "," in a.bench else bench_def(a.bench)
    if not bd or not bd["kind"].startswith("azahar"):
        return cmd_run_once(a)
    prev = row_shots_run(bd["name"], a.row)
    rc = cmd_run_once(a)
    for n in (1, 2):
        rec = row_shots_run(bd["name"], a.row)
        if not retry_needed(rec, prev):
            break
        if rec.get("result") == "tool:stale" and (prev or {}).get("result") == "tool:stale":  # TOOLDET11: the second stale run stops, no third start
            break
        print("retry %d: %s" % (n, "tool:stale" if rec.get("result") == "tool:stale" else frozen(rec)))
        prev, rc = rec, cmd_run_once(a)
    rec = row_shots_run(bd["name"], a.row)
    if rec and rec.get("result") == "tool:stale":  # TOOLDET11: a stale run left after the retries stops the gate (rc 6)
        print("TOOL FAULT: shot stale in the run log %s (the run is not compared). Stop: the gate needs the user or the orchestrator." % rec.get("log_path"))
        rc = rc or 6
    return rc


def retry_needed(rec, prev):  # TOOLDET7: rec is a new run (not prev, by log_path and ts: every run of a row writes one shot folder) that is a tool:stale fault, or a log_pass run whose shots read a frozen or zero target
    if not rec or (prev and rec.get("log_path") == prev.get("log_path") and rec.get("ts") == prev.get("ts")) or rec is prev:
        return False
    return rec.get("result") == "tool:stale" or (rec.get("result") == "log_pass" and bool(frozen(rec)))


def shot_stale_seqs(text):  # TOOLDET11: the seq of each "shot stale" line of a run log (the diag of pm_gpu.c dump_shot: an equal readback while the frame drew)
    return [int(m.group(1)) for m in (re.search(r"shot stale .* seq (\d+)", ln) for ln in text.splitlines()) if m]


# BASE3 (STALEKEEP): a run whose log has a "shot stale" line keeps its folder (game output and shots) before ingest and the
# cleanup remove it. The kept folder is <STALE_DIR>/<ts>/ with the run folder under run/ and info.txt (row, scenario, seqs).
STALE_DIR = Path(os.environ.get("PM_STALE_DIR") or "/home/andrew/Documents/GitHub/papermario-3ds-port/build3ds/out/stale_logs")


def keep_stale_run(slot, text, row, scenario, stale_dir=None):
    """Copies the run folder slot to <stale_dir>/<ts>/run when text has a "shot stale" line. Returns the kept folder, or None."""
    if "shot stale" not in text:
        return None
    root = Path(stale_dir) if stale_dir else STALE_DIR
    ts = time.strftime("%Y%m%d_%H%M%S") + "_%d_%s" % (os.getpid(), uuid.uuid4().hex[:8])
    dst = root / ts
    dst.mkdir(parents=True, exist_ok=True)
    if slot.is_dir():
        shutil.copytree(slot, dst / "run", dirs_exist_ok=True)
    seqs = ",".join(str(x) for x in shot_stale_seqs(text))
    (dst / "info.txt").write_text("row %s\nscenario %s\nstale seqs %s\nsource %s\n" % (row, scenario, seqs, slot), encoding="utf-8")
    print("STALE: run kept at %s (stale seqs %s)" % (dst, seqs), file=sys.stderr)
    return dst


def cmd_run_once(a):
    if "," in a.bench:
        return run_azahar_list(a)
    bd = bench_def(a.bench)
    if not bd:
        print("no bench named %s. See: bench.py list" % a.bench)
        return 4
    kind = bd["kind"]
    env = dict(os.environ, PM_ROW=a.row)
    if kind.startswith("azahar"):
        if not a.why:
            print("run needs --why \"<text>\": the justification line is written before the start. Nothing was run.")
            return 5
        s = scenario(bd["scenario"])
        if not s:
            print("scenario %s is not in azt_scenarios.json. Nothing was run." % bd["scenario"])
            return 5
        if re.search(r"\bshots\b", s.get("debug", "")): env["PM_AZ_EXCL"] = "1"  # TOOLDET6: a shot run holds every Azahar slot (frozen shot reads under host load)
        a.lane = default_lane(a.lane)
        if lane_problem(a.lane):
            print("%s. Nothing was run." % lane_problem(a.lane))
            return 5
        # The key check runs before the start (as in the list path): a stale build starts no Azahar (nothing is spent).
        # A build that changes during the run is caught by a second check, run during the Azahar run (AZTFAST):
        # it voids the run after it: STALE.txt in its shot folder, and cmd_cmp refuses a folder with STALE.txt.
        chk = None
        if not (os.environ.get("PM_BASE_SNAP") or a.build is not None):
            stale = build_stale(a.lane)
            if stale:
                print("%s. Nothing was run." % stale)
                return 5
            prev = row_shots_run(bd["name"], a.row)
            if prev:
                (Path(prev["shot_path"]) / "STALE.txt").unlink(missing_ok=True)
            chk = concurrent.futures.ThreadPoolExecutor(1).submit(build_stale, a.lane)
        speed = a.speed or bd.get("speed", "normal")
        if not linux_azt():
            queue_line()
        PERF.mkdir(parents=True, exist_ok=True)
        with (PERF / ("status_%s.txt" % a.row)).open("a", encoding="utf-8", newline="\n") as f:
            f.write("%s %s scenario %s: measures %s; path azt.ps1 -> run_azahar.ps1; speed %s; lane %s; why %s\n" % (now_iso(), bd["name"], s["name"], ", ".join(measures(bd)), speed, a.lane or "main", a.why))
        for k in ("PM_BENCH_LABEL", "PM_BENCH_BUILD", "PM_BENCH_COMMIT", "PM_BENCH_NAMES"):
            env.pop(k, None)
        env["PM_BENCH_NAMES"] = bd["name"]  # TOOLB5
        env["PM_BENCH_LABEL"] = a.label or bd["name"]
        if a.build is not None:
            env["PM_BENCH_BUILD"] = str(a.build)
        if a.commit:
            env["PM_BENCH_COMMIT"] = a.commit
        cmd = ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(REPO / "3ds" / "tools" / "azt.ps1"), s["name"], "-Row", a.row,
               "-Speed", speed]
        if a.lane:
            cmd += ["-Build", a.lane]
        if s["status"] == "unverified":
            cmd.append("-Try")
        if linux_azt():
            rc = linux_azt_run([s["name"]], a.row, a.lane, speed, env)  # BENCHLX
        else:
            rc = subprocess.run(cmd, cwd=REPO, env=env).returncode
        print("bench %s: azt.ps1 exit %d. azt.ps1 wrote the run record (ingest-last) to 3ds/logs/perf/runs.jsonl." % (bd["name"], rc))
        stale = chk.result() if chk is not None else ""
        if stale:
            rr = row_shots_run(bd["name"], a.row)
            if rr:
                (Path(rr["shot_path"]) / "STALE.txt").write_text(stale + "\n", encoding="utf-8")
            print("%s. The run is void (STALE.txt in its shot folder)." % stale)
            return 5
        return rc
    if kind == "host_test":
        OUT.mkdir(parents=True, exist_ok=True)
        try:
            p = subprocess.run(bd["command"].split(), cwd=REPO, env=env, capture_output=True, text=True, timeout=bd["cap"])
            out, rc = p.stdout + p.stderr, p.returncode
        except subprocess.TimeoutExpired:
            out, rc = "timeout after %s s" % bd["cap"], 6
        log = OUT / ("%s_%s.txt" % (bd["name"], datetime.datetime.now().strftime("%Y%m%d%H%M%S")))
        log.write_text(out, encoding="utf-8")
        print(out[-2000:])
        text_metrics = log_metric_values(bd, out)
        text_metrics["rc"] = float(rc)
        commit = a.commit or git_head()
        recs = [make_run(bd["name"], kind, "host", a.build, commit, a.row, a.label or bd["name"], "pass" if rc == 0 else "fail:%d" % rc,
                         "", posix(log.relative_to(REPO)), None, "", [], text_metrics, [], speed="normal", dirty=git_dirty())]
        ids, _ = append_runs(recs)
        print("run %d: %s rc %d, %s" % (ids[0], bd["name"], rc, "PASS" if rc == 0 else "FAIL"))
        return rc
    print("console_prof: push, then ingest the live log. Run this in Git Bash:")
    print(push_cmd(bd))
    ip = load_defs()["consoles"][bd["host"]]
    print("then: python 3ds/tools/bench.py ingest build3ds/hw_live_log_%s.txt --bench %s --host %s --row %s --label \"%s\""
          % (ip.split(".")[-1], bd["name"], bd["host"], a.row, a.label or bd["name"]))
    return 0


def app_3dsx():
    """The 3dsx that Azahar loads (build.sh copies it here)."""
    return Path(os.environ.get("APPDATA", "")) / "Azahar" / "sdmc" / "3ds" / "PaperMario" / "pm_3ds.3dsx"


def build_at_numbers(commit):
    """Build number build.sh writes for commit: V0 + (commit count - C0), V0 and C0 from 3ds/build_base.txt."""
    v0, c0 = (int(x) for x in (REPO / "3ds" / "build_base.txt").read_text(encoding="utf-8").split()[:2])
    return v0 + int(subprocess.check_output(["git", "rev-list", "--count", commit], cwd=REPO, text=True).strip()) - c0


def push_switches(bd):
    """The bench switches of a console bench (push_base, the recipe, then the profile words), as argv words.
    The recipe comes before the profile words: the first match wins, so a word in the recipe overrides the profile."""
    return [w for w in (load_defs().get("push_base", "") + " " + (bd.get("recipe") or "") + " " + profile_words(bd)).split() if w]


def kit_checkout(commit, scratch, repo=None):
    """KITPIN: writes the files of the kit (libs/ctr-devkit) at the gitlink commit of commit into scratch/libs/ctr-devkit. The kit
    objects are in the module store <common git dir>/modules/libs/ctr-devkit (build_key.module_git). The common git dir, not the
    per-worktree git dir: a worktree has no modules folder of its own (FACT: 1b03e32781 read-tree of 3e4aa8feb5 failed, exit 128).
    A commit without a kit gitlink writes nothing."""
    repo = repo or REPO
    ls = subprocess.run(["git", "ls-tree", commit, "--", "libs/ctr-devkit"], cwd=repo, capture_output=True, text=True, check=True).stdout.split()
    if len(ls) < 4 or ls[1] != "commit":
        return None
    kitc = ls[2]
    common = subprocess.run(["git", "rev-parse", "--git-common-dir"], cwd=repo, capture_output=True, text=True, check=True).stdout.strip()
    store = Path(repo) / common / "modules" / "libs" / "ctr-devkit"
    if not store.is_dir():
        raise RuntimeError("kit module store %s is missing: the kit of %s cannot be built" % (store, commit[:9]))
    dst = scratch / "libs" / "ctr-devkit"
    dst.mkdir(parents=True, exist_ok=True)
    idx = scratch / ".kit_scratch_index"
    kenv = dict(os.environ, GIT_DIR=str(store), GIT_INDEX_FILE=str(idx))
    subprocess.run(["git", "read-tree", kitc], cwd=scratch, env=kenv, capture_output=True, check=True)
    subprocess.run(["git", "-c", "checkout.workers=8", "checkout-index", "-a", "-f", "--prefix=%s/" % dst.as_posix()], cwd=scratch,
                   env=kenv, capture_output=True, check=True)
    idx.unlink()
    return kitc


def scratch_build(commit, gitdir, scratch, lane, row):
    """Archive commit into the scratch folder and build it as lane `lane`: own docker volumes and output
    (scratch/build3ds/lane-<lane>/), never the shared build volumes. Returns (build.sh rc, build number or None)."""
    shutil.rmtree(scratch, ignore_errors=True)
    if scratch.exists():  # CGFX: an empty leftover that a handle keeps (rmtree ignores it): one retry, then mkdir exist_ok
        time.sleep(5)
        shutil.rmtree(scratch, ignore_errors=True)
    scratch.mkdir(parents=True, exist_ok=True)
    # VOLMAN: wt_gc.sh and build.sh keep this folder and its lane volumes while the marker is young (12 h).
    (scratch / ".build_at_in_use").write_text(str(os.getpid()))
    # BUILDO: git checkout-index from a private index (FACT: 2.3 s against 13.5 s for git archive + tarfile on 7728 files;
    # the same bytes, diff -r of both trees empty). The repo index and the worktrees are not touched.
    idx = scratch / ".git_scratch_index"
    genv = dict(os.environ, GIT_INDEX_FILE=str(idx))
    subprocess.run(["git", "read-tree", commit], cwd=REPO, env=genv, capture_output=True, check=True)
    subprocess.run(["git", "-c", "checkout.workers=8", "checkout-index", "-a", "-f", "--prefix=%s/" % scratch.as_posix()], cwd=REPO, env=genv,
                   capture_output=True, check=True)
    idx.unlink()
    # MODEWAIT: checkout-index leaves a submodule folder empty (libs/ctr-devkit); build.sh needs its files (CMakeLists.txt check, banner fallback)
    # KITPIN: the kit files are the gitlink commit's files (kit_checkout), never the working tree of REPO's libs/ctr-devkit (a worktree
    # keeps its own kit checkout at another commit: the same superproject commit then built other bytes).
    kit_checkout(commit, scratch)
    # BASEBIN: no asset copy. assets/us, ver/us/build and the ROM are untracked (git ls-files: 0 files), so the archive has no
    # assets/us and build.sh reads all three from the main folder (build.sh ASSET_BASE: the parent of the git common dir = GIT_DIR).
    # build.sh writes its sync lists under build3ds/lane-<lane> of the scratch folder; create it first.
    (scratch / "build3ds" / ("lane-" + lane)).mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, GIT_DIR=gitdir, PM_BUILD_REV=commit, PM_ROW=row, PM_LANE=lane)
    rc = subprocess.run([shutil.which("sh") or "sh", "3ds/build.sh"], cwd=scratch, env=env).returncode
    if rc != 0:
        return rc, None
    hdr = (scratch / "3ds" / "include" / "pm_build.h").read_text(encoding="utf-8")
    bstr = re.search(r'PM_BUILD_STR "(\d+)', hdr)
    return 0, (int(bstr.group(1)) if bstr else None)


def build_at_dry(bd, a, commit, short, lane, gitdir, scratch, src3dsx):
    """Prints the build, push and ingest commands of build-at for a console bench. Runs nothing."""
    ip = load_defs()["consoles"]["o3ds"]
    print("build-at %s %s --dry-run: nothing is built, pushed or recorded" % (short, bd["name"]))
    print("build:  cd %s && PM_LANE=%s PM_BUILD_REV=%s GIT_DIR=%s PM_ROW=%s sh 3ds/build.sh" % (
        posix(scratch), lane, commit, posix(gitdir), a.row))
    print("push:   PM_ROW=%s PM_SRC3DSX=%s sh 3ds/push_3ds.sh --no-build --ip %s %s" % (
        a.row, posix(src3dsx), ip, " ".join(push_switches(bd))))
    print("ingest: PM_BENCH_DIRTY=0 python 3ds/tools/bench.py ingest build3ds/hw_live_log_%s.txt --bench %s --host o3ds --build %d "
          "--commit %s --row %s --label \"build-at %s\" --device \"%s\" --speed normal"
          % (ip.split(".")[-1], bd["name"], build_at_numbers(commit), commit, a.row, short, DEVICE["o3ds"]))
    return 0


def build_at_console(bd, a, commit, short, gitdir, scratch, src3dsx, lane):
    """Console build-at: build the commit as a lane, push its 3dsx to the O3DS, ingest the live log with the scratch build."""
    ip = load_defs()["consoles"]["o3ds"]
    try:
        rc, build_no = scratch_build(commit, gitdir, scratch, lane, a.row)
        if rc != 0:
            print("build-at %s: build.sh exit %d. Nothing was pushed." % (short, rc))
            return rc
        if not src3dsx.exists():
            print("build-at %s: no %s after the build. Nothing was pushed." % (short, posix(src3dsx)))
            return 5
        hdr = (scratch / "3ds" / "include" / "pm_build.h").read_text(encoding="utf-8")
        sent_b = re.search(r'PM_BUILD_STR "([^"]+)"', hdr).group(1)  # full: lane suffix included, as the boot line prints it
        sent_h = re.search(r'PM_GIT_HASH "([^"]+)"', hdr).group(1)
        env = dict(os.environ, PM_ROW=a.row, PM_SRC3DSX=str(src3dsx), PM_SENT_BUILD=sent_b, PM_SENT_GIT=sent_h)
        t0 = time.time()
        print("build-at %s: build %s pushed to %s" % (short, build_no, ip))
        prc = subprocess.run([shutil.which("sh") or "sh", "3ds/push_3ds.sh", "--no-build", "--ip", ip] + push_switches(bd),
                             cwd=REPO, env=env).returncode
        log = REPO / "build3ds" / ("hw_live_log_%s.txt" % ip.split(".")[-1])
        lb, lc = log_build(log.read_text(encoding="utf-8", errors="replace")) if log.exists() else (None, None)
        if log.exists() and log.stat().st_mtime >= t0 and lb is not None and (lb != build_no or not same_commit(commit, lc)):
            print("build-at %s: STALE BINARY: log build %s git %s, sent %s git %s. Nothing ingested." % (short, lb, lc, build_no, sent_h))
        elif log.exists() and log.stat().st_mtime >= t0:
            ingest_file(log, bd["name"], "o3ds", build_no, commit, a.row, a.label or ("build-at " + short),
                        "log_pass" if prc == 0 else "fail:%d" % prc, "", None, [], device=DEVICE["o3ds"], kind=bd["kind"],
                        speed="normal", dirty=False)
        else:
            print("build-at %s: no live log from this push at %s. Nothing ingested." % (short, posix(log)))
        return prc
    finally:
        shutil.rmtree(scratch, ignore_errors=True)


def cmd_build_at(a):
    bd = bench_def(a.bench)
    console = bool(bd) and bd["kind"] == "console_prof"
    if not bd or not (bd["kind"].startswith("azahar") or console):
        print("build-at runs an Azahar bench (azahar_pic, azahar_stream) or a console_prof bench. %s is not one. Nothing was built." % a.bench)
        return 5
    r = subprocess.run(["git", "rev-parse", "--verify", "--quiet", a.commit + "^{commit}"], cwd=REPO, capture_output=True, text=True)
    if r.returncode != 0:
        print("no commit %s. Nothing was built." % a.commit)
        return 5
    commit = r.stdout.strip()
    short = commit[:9]
    lane = "at_" + short  # own docker volumes and output folder, never the shared build volumes
    gitdir = subprocess.check_output(["git", "rev-parse", "--absolute-git-dir"], cwd=REPO, text=True).strip()
    scratch = REPO / "build3ds" / lane
    src3dsx = scratch / "build3ds" / ("lane-" + lane) / "pm_3ds.3dsx"
    if a.dry_run:
        if not console:
            print("--dry-run prints the console commands only (console_prof benches). Nothing was run.")
            return 5
        return build_at_dry(bd, a, commit, short, lane, gitdir, scratch, src3dsx)
    if console:
        return build_at_console(bd, a, commit, short, gitdir, scratch, src3dsx, lane)
    lane_dir = REPO / "build3ds" / ("lane-" + lane)
    rc = 0
    try:
        rc, build_no = scratch_build(commit, gitdir, scratch, lane, a.row)
        if rc != 0:
            print("build-at %s: build.sh exit %d. Nothing was run." % (short, rc))
            return rc
        if not src3dsx.exists():
            print("build-at %s: no %s after the build. Nothing was run." % (short, posix(src3dsx)))
            return 5
        # BF-4: the run is azt -Build <lane> on this 3dsx (its own lane folder). The main 3dsx and %APPDATA% are not touched.
        # The ingest refuses the record when the boot line build differs from build_no (ingest-last).
        lane_dir.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src3dsx, lane_dir / "pm_3ds.3dsx")
        why = a.why or ("build-at %s of %s: the committed code at %s, no working tree change, picture on an older build"
                        % (short, a.bench, short))
        os.environ["PM_BENCH_DIRTY"] = "0"
        try:
            rc = cmd_run(argparse.Namespace(bench=a.bench, row=a.row, why=why, label=a.label or ("build-at " + short),
                                            build=build_no, commit=commit, speed=None, lane=lane))
        finally:
            os.environ.pop("PM_BENCH_DIRTY", None)
    finally:
        shutil.rmtree(lane_dir, ignore_errors=True)
        shutil.rmtree(scratch, ignore_errors=True)
    return rc


BASE_KEEP = 5  # the base store keeps this many commits (the oldest is removed first)
CHECK_PURE = True  # BASEKEEP2: base --check --shots picks its candidate without removing an entry; seeded test 3ds/tests/basebin/test_basecheck.py
RESTORE_KEPT = True  # BASEKEEP2: a check rerun that stores nothing puts the checked entry back; seeded test as above
BASEBIN_KEEP = 6  # BASEBIN: the basebin store keeps this many base builds (3dsx 38 MB, elf 246 MB each)
BASE_FILL = ("mdl5_iwa10_det", "spot_mac01_det")  # TOOLB10: warm byte scenes, in the order the rows run them; battle_start_f182_cold is cold by design (no base)
BASE_ROW = "BASECACHE"


def main_root():
    """The main folder of this repo. A worktree's git common dir is the main .git folder."""
    common = subprocess.check_output(["git", "rev-parse", "--git-common-dir"], cwd=REPO, text=True).strip()
    return (REPO / common).resolve().parent


def store_root():
    """The shared base store: one folder for every worktree, in the main folder."""
    return main_root() / "build3ds" / "basecache"


def base_commit(commit=None):
    """Full id of commit, else the merge-base of HEAD with main. None when git does not know it."""
    args = ["git", "rev-parse", "--verify", "--quiet", commit + "^{commit}"] if commit else ["git", "merge-base", "HEAD", "main"]
    r = subprocess.run(args, cwd=REPO, capture_output=True, text=True)
    return r.stdout.strip() if r.returncode == 0 and r.stdout.strip() else None


def load_index():
    try:
        return json.loads((store_root() / "index.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {"commits": {}}


def save_index(idx):
    store_root().mkdir(parents=True, exist_ok=True)
    (store_root() / "index.json").write_text(json.dumps(idx, indent=1) + "\n", encoding="utf-8")


SCEN_KEYS = ("debug", "extra", "until", "first_marker", "cap", "deadline")


def scen_hash(s):
    """BASEKEY: 12 hex digits of the scenario fields that change a run."""
    d = {k: (s or {}).get(k) for k in SCEN_KEYS}
    return hashlib.sha1(json.dumps(d, sort_keys=True).encode("utf-8")).hexdigest()[:12]


_KEYS = {}


def basebin_root():
    """BASEBIN: the shared store of base builds, one folder for every worktree, in the main folder."""
    return main_root() / "build3ds" / "basebin"


def basebin_key(commit):
    """BASEBIN: the content key of the base build of commit (basebin.build_key). Kept for this process; cleared after a build."""
    if "assets" not in _KEYS:
        _KEYS["assets"] = bb.asset_hash(main_root())
    if commit not in _KEYS:
        _KEYS[commit] = bb.build_key(REPO, main_root(), commit, build_at_numbers(commit), _KEYS["assets"])
    return _KEYS[commit]


def shots_key(commit, bench):
    """Cache safety: the content key of the stored base shots of bench at commit. Inputs: the base build key, the bench and
    scenario definitions (all fields), the Azahar program of slot 1, the runner scripts azt.ps1, run_azahar.ps1, azslot.ps1 and the Azahar config (run_azahar.sh, azcfg_det.sh, qt-config.ini)."""
    bd = bench_def(bench) or {}
    s = scenario(bd.get("scenario") or "") or {}
    exe = main_root() / "build3ds" / "azslots" / "slot1" / "azahar.exe"
    run = [REPO / "3ds" / "tools" / "azt.ps1", REPO / "3ds" / "run_azahar.ps1", REPO / "3ds" / "tools" / "azslot.ps1",
           REPO / "3ds" / "run_azahar.sh", REPO / "3ds" / "tools" / "azcfg_det.sh", REPO / "3ds" / "tools" / "azahar" / "qt-config.ini"]  # TOOLDET4 fix: the Azahar config and its runner are inputs too
    # DETDROP: a PM_DEBUG_ADD switch (drec=220:1 ...) changes the shots, so it is a key input. Without it the key is the old one (no line added).
    dbg_add = os.environ.get("PM_DEBUG_ADD", "")
    return "\n".join(["shots v1", "build %s" % bb.sha1_bytes(basebin_key(commit).encode("utf-8")),
                      "bench %s" % json.dumps(bd, sort_keys=True), "scenario %s" % json.dumps(s, sort_keys=True),
                      "azahar %s" % (bb.sha1_file(exe) if exe.exists() else "none")]
                     + ["runner %s %s" % (p.name, bb.sha1_file(p) if p.exists() else "none") for p in run]
                     + (["debug add %s" % dbg_add] if dbg_add else []))


def drop_stored(commit, bench):
    """Removes the stored shots of bench at commit and its index.json entry. True when something was removed."""
    d = store_root() / commit / bench
    idx = load_index()
    ent = idx["commits"].get(commit)
    listed = bool(ent and bench in ent["benches"])
    if not d.exists() and not listed:
        return False
    shutil.rmtree(d, ignore_errors=True)
    if ent:
        ent["benches"] = [b for b in ent["benches"] if b != bench]
        if not ent["benches"]:
            del idx["commits"][commit]
        save_index(idx)
    return True


def stored_why(commit, bench):
    """BASEKEEP2: "" when the store holds the shots of bench at commit for the inputs of now, "missing" when it holds none, else the
    reason of a failed check. Removes nothing (base --check --shots reads every entry with the bench and scenario definitions of
    its own checkout: a bench of a row branch that main does not define yet has another key there)."""
    d = store_root() / commit / bench
    if not ((d / "meta.json").exists() and shot_names(d)):
        return "missing"
    try:
        meta = json.loads((d / "meta.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        meta = {}
    if meta.get("key") != shots_key(commit, bench):
        return "stored for other inputs (content key differs): stale, removed"
    files = sorted(p.name for p in d.iterdir() if p.is_file() and p.name != "meta.json")
    have = meta.get("out_sha1") or {}
    if sorted(have) != files or any(bb.sha1_file(d / n) != h for n, h in have.items()):
        return "a stored file differs from its hash: removed"
    return ""


def stored(commit, bench, drop=False):
    """True when the store holds the shots of bench at commit for the inputs of now. Cache safety: meta.json holds the content
    key (shots_key) and the sha1 of every stored file; every use checks both. TOOLDET10: a failed entry is removed only when the
    caller writes the base (drop=True: bench.py base and the base fill). cmp and the checks only report it and keep it."""
    why = stored_why(commit, bench)
    if why and why != "missing":
        if drop:
            print("base %s at %s: %s" % (bench, commit[:9], why))
            drop_stored(commit, bench)
        else:
            print("base %s at %s: %s (kept: only bench.py base replaces a base)" % (bench, commit[:9], why.split(":")[0]))
    return not why


def index_add(commit, bench):
    """BASEKEEP2: lists bench under commit in index.json (no prune). base --check --shots puts a kept entry back with it."""
    idx = load_index()
    ent = idx["commits"].setdefault(commit, {"short": commit[:9], "benches": []})
    if bench not in ent["benches"]:
        ent["benches"].append(bench)
    save_index(idx)


def store_base(commit, bench, scenario_name, shots, log, info):
    """Copies the shots and the log of one run into the store, records it in index.json and drops the oldest commits beyond BASE_KEEP.
    Cache safety: a temp folder gets the files, their sha1 and the content key, then one rename makes it the entry."""
    dst = store_root() / commit / bench
    tmp = dst.with_name(bench + ".tmp.%d" % os.getpid())
    shutil.rmtree(tmp, ignore_errors=True)
    tmp.mkdir(parents=True)
    names = sorted(p.name for p in shots.iterdir() if p.is_file()) if shots.is_dir() else []
    for n in names:
        shutil.copy2(shots / n, tmp / n)
    if log.exists():
        shutil.copy2(log, tmp / "run.log")
    out = {p.name: bb.sha1_file(p) for p in sorted(tmp.iterdir()) if p.is_file()}
    meta = dict(info, commit=commit, bench=bench, scenario=scenario_name, shots=names, stored=now_iso(), key=shots_key(commit, bench), out_sha1=out)
    (tmp / "meta.json").write_text(json.dumps(meta, indent=1) + "\n", encoding="utf-8")
    shutil.rmtree(dst, ignore_errors=True)
    os.rename(tmp, dst)
    idx = load_index()
    ent = idx["commits"].pop(commit, {"short": commit[:9], "benches": []})
    if bench not in ent["benches"]:
        ent["benches"].append(bench)
    idx["commits"][commit] = ent
    for old in list(idx["commits"])[:-BASE_KEEP]:
        shutil.rmtree(store_root() / old, ignore_errors=True)
        del idx["commits"][old]
    save_index(idx)
    return names


BASE_ADOPT_MAX = 4  # BASEREUSE: after this many adoptions of a bench the next row runs a full base (base_adopt)
NONINPUT = ("docs/", "3ds/logs/", "build3ds/out/", ".claude/", "CLAUDE.md")  # BASEREUSE: paths that no run or base reads (inputs_equal); build3ds/out holds the gate outputs the gate commit adds with git add -f
MEASURE_TOOLS = ("3ds/tools/bench.py", "3ds/tools/basebin.py", "3ds/tools/bench_defs.json", "3ds/tools/azt_scenarios.json", "3ds/tools/azahar/qt-config.ini", "3ds/tools/azahar/options.ini", "3ds/run_azahar.sh", "3ds/tools/azcfg_det.sh")  # BASEREUSE; TOOLDET4: the Azahar config tools: the tools of a measure (tools_hash)


def changed_paths(a, b):  # BASEREUSE: the paths that differ between commits a and b; None when git cannot compare them
    r = subprocess.run(["git", "diff", "--name-only", a, b], cwd=REPO, capture_output=True, text=True)
    return [x for x in r.stdout.splitlines() if x] if r.returncode == 0 else None


def inputs_equal(a, b):  # BASEREUSE: True when a and b differ in NONINPUT paths only (False when git cannot tell)
    ps = changed_paths(a, b)
    return ps is not None and all(p.startswith(NONINPUT) for p in ps)


def shot_sha(c, b):  # BASEREUSE: the sha1 of every stored file of the base of b at c, run.log left out
    m = json.loads((store_root() / c / b / "meta.json").read_text(encoding="utf-8"))
    return {k: v for k, v in (m.get("out_sha1") or {}).items() if k != "run.log"}


def tools_hash():  # BASEREUSE: the sha1 of the measure tools (path and content; "none" when a file is missing)
    txt = "".join("%s %s\n" % (p, bb.sha1_file(REPO / p) if (REPO / p).exists() else "none") for p in MEASURE_TOOLS)
    return bb.sha1_bytes(txt.encode("utf-8"))


def ledger(upd=None):  # BASEREUSE: adoptions since the last full base, per bench (adopt.json in the store); upd adds to it
    try:
        d = json.loads((store_root() / "adopt.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        d = {}
    if upd is not None:
        d.update(upd)
        store_root().mkdir(parents=True, exist_ok=True)
        (store_root() / "adopt.json").write_text(json.dumps(d, indent=1) + "\n", encoding="utf-8")
    return d


def copy_entry(src, dst, b, info):  # BASEREUSE: the stored base of b at src copied to dst (store_base, src meta kept, info added)
    sd = store_root() / src / b
    meta = json.loads((sd / "meta.json").read_text(encoding="utf-8"))
    tmp = store_root() / ("copy.tmp.%d" % os.getpid())
    shutil.rmtree(tmp, ignore_errors=True)
    tmp.mkdir(parents=True)
    try:
        for n in shot_names(sd):
            shutil.copy2(sd / n, tmp / n)
        keep = {k: meta.get(k) for k in ("row", "label", "build_no", "run_log_path", "scen_hash", "tools")}
        store_base(dst, b, meta.get("scenario"), tmp, sd / "run.log", dict(keep, **info))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def cmppass_put(row, bench, base, rr, ok):  # BASEREUSE: the cmp pass record of bench under row (base_adopt reads it); a failed cmp removes it
    f = store_root() / "cmppass" / row / (bench + ".json")
    if not ok:
        f.unlink(missing_ok=True)
        return
    f.parent.mkdir(parents=True, exist_ok=True)
    rec = {"row": row, "bench": bench, "base": base, "run_commit": (rr or {}).get("commit") or "", "dirty": (rr or {}).get("dirty"),
           "tools": tools_hash(), "shots": shot_sha(base, bench), "time": now_iso()}
    f.write_text(json.dumps(rec, indent=1) + "\n", encoding="utf-8")


def base_of(c, b):  # BASEREUSE: the stored commit whose base of b holds for c: c, else the newest stored commit with the same inputs
    if not stored_why(c, b):
        return c
    idx = load_index()["commits"]
    return next((s for s in reversed(list(idx)) if s != c and b in idx[s]["benches"] and not stored_why(s, b) and inputs_equal(s, c)), None)


def base_alias(c, b):  # BASEREUSE: True when a copy gave c its base of b (base_of finds a stored commit with the same inputs)
    s = base_of(c, b)
    if not s or s == c:
        return False
    copy_entry(s, c, b, {"alias_of": s})
    print("base %s at %s: same inputs as %s: copied. No build, no run." % (b, c[:9], s[:9]))
    return True


def adopt_why(rec, tip, par, n):  # BASEREUSE: "" when the cmp pass rec may give its bench a base at the merge, else the reason
    b = rec["bench"]
    run_c = base_commit(rec["run_commit"]) if rec.get("run_commit") else None
    pb = base_of(par, b)
    if n >= BASE_ADOPT_MAX:
        return "full base due (%d adoptions since the last full base)" % n
    if rec.get("tools") != tools_hash():
        return "the measure tools changed since the cmp"
    if rec.get("dirty") is not False:
        return "the row run had uncommitted changes (dirty %s)" % rec.get("dirty")
    if not (tip and run_c and inputs_equal(run_c, tip)):
        return "the row run is not at the inputs of the branch tip"
    if not pb:
        return "main before the merge (%s) has no stored base" % par[:9]
    if shot_sha(pb, b) != rec.get("shots"):
        return "the base at %s differs from the base of the row cmp" % pb[:9]
    if json.loads((store_root() / pb / b / "meta.json").read_text(encoding="utf-8")).get("tools") != rec["tools"]:
        return "the base at %s was made by other measure tools" % pb[:9]
    return ""


def base_adopt(a):  # BASEREUSE: the cmp pass records of row give its benches a base at the merge commit a.commit (parent a.parent)
    row = a.adopt
    dst = base_commit(a.commit)
    par = base_commit(a.parent) if a.parent else None
    tip = base_commit("refs/heads/" + row)
    d = store_root() / "cmppass" / row
    recs = sorted(d.glob("*.json")) if d.is_dir() else []
    if not dst or not par or not recs:
        print("adopt %s: nothing adopted (no merge commit, parent or cmp pass record of the row)" % row)
        return 0
    for f in recs:
        rec = json.loads(f.read_text(encoding="utf-8"))
        b = rec["bench"]
        why = adopt_why(rec, tip, par, ledger().get(b, 0))
        if why:
            print("adopt %s %s: refused: %s" % (row, b, why))
            continue
        pb = base_of(par, b)
        copy_entry(pb, dst, b, {"adopted_from": {"row": row, "base": rec["base"], "parent_base": pb}})
        n = ledger({b: ledger().get(b, 0) + 1})[b]
        print("adopt %s %s: stored at %s, copy of %s (adoption %d of %d)" % (row, b, dst[:9], pb[:9], n, BASE_ADOPT_MAX))
    shutil.rmtree(d, ignore_errors=True)
    return 0


def base_records(bench, row, label, commit, since):
    """The run records of bench under row with this label at commit, written at or after since (an ISO time), in file order."""
    return [r for r in read_runs() if r.get("bench") == bench and r.get("row") == row and r.get("label") == label
            and same_commit(r.get("commit") or "", commit) and (r.get("ts") or "") >= since]


def snap_shots(shots, scenario_name, log=None):
    """Copies the shot folder of one run into PM_BASE_SNAP (set by base_run) as <snap>/<NN>_<scenario>. Returns the copy's path,
    None when PM_BASE_SNAP is not set or the folder holds no shot. Each start empties the shared shot archive, so the second
    run of a list would otherwise hide the shots of the first."""
    snap = os.environ.get("PM_BASE_SNAP")
    shots = Path(shots)
    if not snap or not shots.is_dir() or not shot_names(shots):
        return None
    root = Path(snap)
    root.mkdir(parents=True, exist_ok=True)
    dst = root / ("%02d_%s" % (len(list(root.iterdir())) + 1, scenario_name))
    shutil.copytree(shots, dst)
    if log and Path(log).is_file():
        shutil.copy2(log, str(dst) + ".log")  # BASELOG: the run log beside its shot copy
    return str(dst)


def first_diff_frame(run, shot_name):
    """BASENOISE2: the game frame of the shot shot_name (NNNN_...ppm) of a run, from the run log line "shot N frame F"; "?" when the log has none."""
    try:
        n = int(shot_name[:4])
        lg = Path((run.get("shot_path") or "") + ".log").read_text(encoding="utf-8", errors="replace")
    except (ValueError, OSError):
        return "?"
    m = re.search(r"shot %d frame (\d+)" % n, lg)
    return m.group(1) if m else "?"


def keep_logs(keep, first, last):
    """BASELOG: copies the run log of each run of a differing pair (snap_shots wrote <shot copy>.log) to keep/a.log and keep/b.log."""
    got = []
    for k, r in (("a", first), ("b", last)):
        lg = Path((r.get("shot_path") or "") + ".log")
        if lg.is_file():
            shutil.copy2(lg, Path(keep) / (k + ".log")); got.append(k + ".log")
    return got


FHASH_RX = re.compile(r"fhash f(\d+) h ([0-9a-f]{16}) draws (\d+) words (\d+)")


def shot_names(d):
    """FRAMEHASH4: the compared files of a shot folder: the *.ppm shots, fhash.txt (frame hashes), drec.txt (HOSTCORE2: draw records) and gst.txt (DO0: state hashes), sorted."""
    d = Path(d)
    return sorted(p.name for p in d.glob("*.ppm")) + [n for n in ("fhash.txt", "drec.txt", "gst.txt") if (d / n).is_file()]


def ppm_payload(b):  # TOOLDET9: the pixel bytes of a P6 ppm (the header up to the maxval and one white space); other bytes as they are
    m = re.match(rb"P6\s+\d+\s+\d+\s+\d+\s", b)
    return b[m.end():] if m else b


def shot_defect(d):  # TOOLDET9: "" when the shots of folder d are pictures, else the reason a base must not store them
    """A base holds the byte reference of cmp. A zero shot (no pixel set, or all bytes 0) is no scene picture; a folder of two or more
    shots that all show one picture (one payload sha1) is a frozen copy. Both are refused at store time (base_run)."""
    ppm = sorted(Path(d).glob("*.ppm"))
    hs = []
    for p in ppm:
        pay = ppm_payload(p.read_bytes())
        if not pay or pay.count(0) == len(pay):
            return "zero shot %s" % p.name
        hs.append(hashlib.sha1(pay).hexdigest())
    if len(hs) >= 2 and len(set(hs)) == 1:
        return "%d shots repeat one picture" % len(hs)
    return ""


def fhash_extract(log, folder):
    """FRAMEHASH4: the fhash entries of a log as folder/fhash.txt, one line `f<n> h <h> draws <d> words <w>` each. Returns the count."""
    rows = ["f%s h %s draws %s words %s" % m.groups() for m in FHASH_RX.finditer(Path(log).read_text(encoding="utf-8", errors="replace"))]
    if rows:
        Path(folder).mkdir(parents=True, exist_ok=True)
        (Path(folder) / "fhash.txt").write_text("\n".join(rows) + "\n", encoding="utf-8")
    return len(rows)


def fhash_cmp(a, b):
    """FRAMEHASH4: (bad, lines) for two fhash.txt files: per frame `f<n> equal` or `f<n> DIFF`, then `<k>/<n> frames equal`."""
    la, lb = Path(a).read_text(encoding="utf-8").split("\n")[:-1], Path(b).read_text(encoding="utf-8").split("\n")[:-1]
    out, eq = [], 0
    for i, x in enumerate(la):
        f = x.split(" ")[0]
        if i < len(lb) and lb[i] == x: eq += 1; out.append("  %s equal" % f)
        else: out.append("  %s DIFF (rerun with fhashdraw=%s to name the draw)" % (f, f[1:]))
    out.append("%d/%d frames equal" % (eq, len(la)))
    return (0 if eq == len(la) == len(lb) and la else 1), out


def ingest_fhash(bd, log, shot):
    """FRAMEHASH4: a run of a bench of kind azahar_hash (kind of its bench entry, FRAMEHASH5) gets fhash.txt. Returns the count, 0 for other kinds."""
    return fhash_extract(log, shot) if bd and bd.get("kind") == "azahar_hash" else 0


def drec_cmp(a, b):
    """HOSTCORE2: (bad, lines) for two drec.txt files, compared line by line. The first differing line names its draw block: `drec draw <seq> DIFF`."""
    la, lb = Path(a).read_text(encoding="utf-8").split("\n"), Path(b).read_text(encoding="utf-8").split("\n")
    seq, nd = "?", sum(1 for x in la if x.startswith("draw "))
    for i in range(max(len(la), len(lb))):
        x = la[i] if i < len(la) else None
        if x is not None and x.startswith("draw "): seq = x.split(" ")[1]
        y = lb[i] if i < len(lb) else None
        if x != y:
            return 1, ["  drec draw %s DIFF line %d: base %r, row %r" % (seq, i + 1, x, y)]
    return (0 if nd else 1), ["  drec %d draws equal" % nd if nd else "  drec.txt has no draw"]


def gst_cmp(a, b):
    """DO0: (bad, lines) for two gst.txt files, compared line by line. The first differing line names its draw: `gst draw <seq> DIFF`."""
    la, lb = Path(a).read_text(encoding="utf-8").split("\n"), Path(b).read_text(encoding="utf-8").split("\n")
    nd = sum(1 for x in la if x.startswith("d "))
    for i in range(max(len(la), len(lb))):
        x = la[i] if i < len(la) else None
        y = lb[i] if i < len(lb) else None
        if x != y:
            seq = next((t.split(" ")[1] for t in (x, y) if t and t.startswith("d ")), "?")
            return 1, ["  gst draw %s DIFF line %d: base %r, row %r" % (seq, i + 1, x, y)]
    return (0 if nd else 1), ["  gst %d draws equal" % nd if nd else "  gst.txt has no draw"]


def shot_hashes(rec):  # TOOLDET4/TOOLDET6: (distinct h, n, seqs) of the "shot read dma" lines of a run: the log is <shot_path>.log, else log_path
    hs, seqs = [], []
    cands = [str(rec.get("shot_path") or "") + ".log", str(rec.get("log_path") or ""),
             str(REPO / "build3ds" / "azt" / "logs" / ((rec.get("scene") or "x") + ".txt"))]
    log = next((p for p in cands if p and p != ".log" and Path(p).is_file()), None)
    try:
        for ln in Path(log or "x").read_text(errors="replace").splitlines():
            m = re.search(r"shot read dma .* h ([0-9a-f]{8})", ln)
            if m:
                hs.append(m.group(1))
                s = re.search(r"seq (\d+)", ln)
                seqs.append(int(s.group(1)) if s else -1)
    except OSError:
        pass
    return len(set(hs)), len(hs), seqs, (hs[0] if hs else "")

def shot_zero_lines(rec):  # TOOLDET7: the first "shot read dma" line with zero 1 and draws above 0, as (index, seq, draws), else None
    cands = [str(rec.get("shot_path") or "") + ".log", str(rec.get("log_path") or ""),
             str(REPO / "build3ds" / "azt" / "logs" / ((rec.get("scene") or "x") + ".txt"))]
    log = next((p for p in cands if p and p != ".log" and Path(p).is_file()), None)
    try:
        lines = Path(log or "x").read_text(errors="replace").splitlines()
    except OSError:
        return None
    i = 0
    for ln in lines:
        if "shot read dma " not in ln:
            continue
        i += 1
        if re.search(r"\bzero 1\b", ln):
            d = re.search(r"draws (\d+)", ln)
            sq = re.search(r"seq (\d+)", ln)
            dr = int(d.group(1)) if d else 0
            if dr > 0:
                return (i, int(sq.group(1)) if sq else -1, dr)
    return None

def frozen(rec):  # TOOLDET6: a run whose shots all show one h while the game advanced (2 or more seq values) read a frozen buffer
    d, n, seqs, h = shot_hashes(rec)
    if n >= 3 and d == 1 and len(set(seqs)) >= 2:
        return "frozen: %d shots h %s seq %d-%d" % (n, h, min(seqs), max(seqs))
    zs = shot_zero_lines(rec)  # TOOLDET7: a zero target (the clear value) is no scene picture
    if zs:
        return "zero: shot %d seq %d draws %d" % zs
    st = stale_run(rec)  # SEWERDIM5: a stale copy repeats one h over consecutive shots while seq rises (a partial freeze)
    if st:
        return st
    return None

def stale_run(rec):  # SEWERDIM5: 3 or more consecutive "shot read dma" lines with one h and seq rising, else None
    hs, sq = [], []
    cands = [str(rec.get("shot_path") or "") + ".log", str(rec.get("log_path") or ""),
             str(REPO / "build3ds" / "azt" / "logs" / ((rec.get("scene") or "x") + ".txt"))]
    log = next((p for p in cands if p and p != ".log" and Path(p).is_file()), None)
    try:
        for ln in Path(log or "x").read_text(errors="replace").splitlines():
            m = re.search(r"shot read dma .* h ([0-9a-f]{8})", ln)
            if m:
                hs.append(m.group(1))
                s = re.search(r"seq (\d+)", ln)
                sq.append(int(s.group(1)) if s else -1)
    except OSError:
        return None
    run, best = 0, (0, -1, "")
    for i in range(len(hs)):
        run = run + 1 if (i > 0 and hs[i] == hs[i - 1] and sq[i] > sq[i - 1]) else 1
        if run > best[0]:
            best = (run, i, hs[i])
    if best[0] >= 3:
        return "stale: %d consecutive shots h %s ending at seq %d" % (best[0], best[2], sq[best[1]])
    return None

def shots_diff(a, b):
    """"" when the two shot folders hold the same shot names with the same bytes, else a text for the first difference."""
    an = shot_names(a)
    bn = shot_names(b)
    if not an:
        return "no shots in %s" % posix(a)
    if an != bn:
        return "shot names differ: %d and %d shots" % (len(an), len(bn))
    for n in an:
        if md5_of(Path(a) / n) != md5_of(Path(b) / n):
            return "%s differs" % n
    return ""


def shots_diff_all(a, b):
    """BASEKEEP: [(name, text)] for every shot name of either folder that is missing in one or differs: a .ppm gives its
    differing pixel count and bounding box (compare_ppm, no PNG), fhash.txt gives "text differs". [] when equal."""
    an, bn = shot_names(a), shot_names(b)
    out = []
    for n in sorted(set(an) | set(bn)):
        if n not in an or n not in bn:
            out.append((n, "missing in %s" % ("b" if n not in bn else "a")))
            continue
        if md5_of(Path(a) / n) == md5_of(Path(b) / n):
            continue
        if not n.endswith(".ppm"):
            out.append((n, "text differs"))
            continue
        r = compare_ppm(Path(a) / n, Path(b) / n, None)
        if r is None:
            out.append((n, "bytes differ, pixels equal"))
        elif "size" in r:
            out.append((n, "size " + r["size"]))
        else:
            x0, y0, x1, y1 = r["bbox"]
            out.append((n, "px %d bbox x%d..%d y%d..%d" % (r["px"], x0, x1, y0, y1)))
    return out


BASE_TWICE = 2  # a base is stored only when this many warm runs of its scenario in one list are byte-equal on every shot
BASE_MAX_RUNS = 6  # BASEKEY: a list of 2, then single runs until two warm runs pass (TOOLDET7: up to 3 attempts per run of the pair)


def base_warm(bd, row, label, commit, since):
    """BASEKEY: (recs, warm): the run records of bd since since, and those of them that are log_pass and warm."""
    recs = base_records(bd["name"], row, label, commit, since)
    warm = [r for r in recs if r.get("result") == "log_pass" and r.get("warm") == 1 and not frozen(r)]  # TOOLDET7: a frozen or zero run is retried, not warm
    return recs, warm


def base_retried(recs):  # BASE2: a tool:stale start that a later start of the same list retried is not a base result (the retry counts)
    return [r for i, r in enumerate(recs) if not (r.get("result") == "tool:stale" and i + 1 < len(recs))]


def base_pending(recs):  # BASE2: another start can still make this base: no failed result, and no second tool:stale in a row
    res = [r.get("result") for r in recs]
    if any(x not in ("log_pass", "tool:stale") for x in res):
        return False
    return not any(a == "tool:stale" and b == "tool:stale" for a, b in zip(res, res[1:]))


def base_run(bds, commit, build_no, row, lane, label, why):
    """Runs the benches bds in one azt list of two starts (one kept slot: bds, then bds again), then single starts (at most
    BASE_MAX_RUNS) until two warm log_pass runs exist; the last two warm runs are compared (snap_shots copies each run's
    shots), and a bench is stored only when they are byte-equal on every shot. A bench whose runs differ is not stored and
    the rc is 1. lane "" is the main folder build. Returns the rc of the run."""
    name = ",".join(b["name"] for b in bds)
    snap = REPO / "build3ds" / "basesnap" / (lane or "main")
    shutil.rmtree(snap, ignore_errors=True)
    since = now_iso()
    os.environ["PM_BASE_SNAP"] = str(snap)
    os.environ["PM_AZ_EXCL"] = "1"  # TOOLDET6: base runs are shot runs: exclusive Azahar
    try:
        rc = cmd_run(argparse.Namespace(bench=",".join([name] * BASE_TWICE), row=row, why=why, label=label, build=build_no, commit=commit,
                                        speed=None, lane=lane))
        # TOOLB4: a base retry asks for the slot of its list (azt.ps1 PM_AZT_BASE_SLOT)
        recs = base_warm(bds[0], row, label, commit, since)[0]
        m = re.search(r"slot(\d+)", (recs[-1].get("log_path") or "") if recs else "")
        if m:
            os.environ["PM_AZT_BASE_SLOT"] = m.group(1)
        n = BASE_TWICE
        while n < BASE_MAX_RUNS:
            need = [bd for bd in bds if len(base_warm(bd, row, label, commit, since)[1]) < BASE_TWICE
                    and base_pending(base_warm(bd, row, label, commit, since)[0])]  # BASE2: a stale start is retried, a second stops
            if not need:
                break
            nf = sum(1 for bd in bds for r in base_warm(bd, row, label, commit, since)[0] if r.get("result") == "log_pass" and r.get("warm") == 1 and frozen(r))
            if nf:
                print("retry %d: frozen/zero" % nf)  # TOOLDET7
            rc = cmd_run(argparse.Namespace(bench=",".join(b["name"] for b in need), row=row, why=why, label=label, build=build_no,
                                            commit=commit, speed=None, lane=lane))
            n += 1
    finally:
        os.environ.pop("PM_BASE_SNAP", None)
        os.environ.pop("PM_AZT_BASE_SLOT", None)  # TOOLB4
        os.environ.pop("PM_AZ_EXCL", None)  # TOOLDET6
    bad = 0
    for bd in bds:
        s = scenario(bd["scenario"])
        recs, warm = base_warm(bd, row, label, commit, since)
        if any(r.get("result") != "log_pass" for r in base_retried(recs)):  # BASE2: the retry of a stale start counts
            print("base %s: not stored (run results %s)." % (bd["name"], ", ".join(str(r.get("result")) for r in recs) or "none"))
            bad += 1
            continue
        if len(warm) < BASE_TWICE:
            print("base %s: fewer than two warm runs in %d starts (warm %s), not stored." % (bd["name"], len(recs), ", ".join(str(r.get("warm")) for r in recs)))
            bad += 1
            continue
        first, last = warm[-2], warm[-1]
        sa, sb = re.search(r"slot(\d+)", first.get("log_path") or ""), re.search(r"slot(\d+)", last.get("log_path") or "")
        if not sa or not sb or sa.group(1) != sb.group(1):
            print("base %s: TOOL FAULT: the two runs ran on slots %s and %s, not stored." % (bd["name"], sa.group(1) if sa else "?", sb.group(1) if sb else "?"))
            bad += 1
            continue
        # ISEED: a log-only bench (needs_picture false) makes no shot folder; the stored base is its log (store_base copies run.log)
        logonly = not s.get("needs_picture", True) and not Path(last.get("shot_path") or "x").is_dir()
        diff = "" if logonly else shots_diff(first.get("shot_path") or "", last.get("shot_path") or "")
        ha, hb = shot_hashes(first), shot_hashes(last)  # TOOLDET4
        fz = [(lab, frozen(r)) for lab, r in (("a", first), ("b", last)) if frozen(r)]  # TOOLDET6: a frozen run is a tool fault
        if fz:
            for lab, text in fz:
                print("base %s: TOOL FAULT: run %s %s, not stored." % (bd["name"], lab, text))
            bad += 1
            continue
        print("base %s: hashes a %d/%d b %d/%d" % (bd["name"], ha[0], ha[1], hb[0], hb[1]))
        if diff:
            # BASEKEEP: keep both shot sets of the pair and name every differing shot
            fails = shots_diff_all(first.get("shot_path") or "", last.get("shot_path") or "")
            keep = REPO / "build3ds" / "basesnap_fail" / (lane or "main") / time.strftime("%Y%m%d-%H%M%S")
            shutil.copytree(first["shot_path"], keep / "a")
            shutil.copytree(last["shot_path"], keep / "b")
            logs = keep_logs(keep, first, last)  # BASELOG
            ff = first_diff_frame(first, fails[0][0])  # BASENOISE2: the frame of the first differing shot, from the run log
            print("base %s: two runs differ, not stored, %d shots: %s, kept at %s, logs %s, first differing shot %s at frame %s" % (
                bd["name"], len(fails), "; ".join("%s %s" % f for f in fails), keep, " ".join(logs) or "none", fails[0][0], ff))
            bad += 1
            continue
        sdef = "" if logonly else shot_defect(Path(last["shot_path"]))  # TOOLDET9: a zero or repeated base is refused at store time
        if sdef:
            print("base %s: TOOL FAULT: %s, not stored." % (bd["name"], sdef))
            bad += 1
            continue
        names = store_base(commit, bd["name"], s["name"], Path(last["shot_path"]), REPO / "build3ds" / "azt" / "logs" / (s["name"] + ".txt"),
                           {"row": row, "label": label, "build_no": build_no, "run_log_path": last.get("log_path"),
                            "two_runs_log_paths": [first.get("log_path"), last.get("log_path")], "scen_hash": scen_hash(s), "tools": tools_hash()})  # BASEREUSE
        print("base %s at %s: two runs equal, stored %d shots at %s" % (bd["name"], commit[:9], len(names), store_root() / commit / bd["name"]))
        ledger({bd["name"]: 0})  # BASEREUSE: a full base resets the adoption count
    shutil.rmtree(snap, ignore_errors=True)
    return rc if rc else (1 if bad else 0)


def drop_base_lane(lane, bds):
    """A base lane is spent once its shots are stored: its shot folders, Azahar copies and docker volumes go (as wt_gc does for a worktree)."""
    for bd in bds:
        s = scenario(bd["scenario"])
        if s:
            shutil.rmtree(SHOTS / s["name"] / lane, ignore_errors=True)
    homes = list((REPO / "build3ds" / "azslots").glob("slot*/user/sdmc/3ds/PaperMario"))
    if os.environ.get("APPDATA"):
        homes.append(Path(os.environ["APPDATA"]) / "Azahar" / "sdmc" / "3ds" / "PaperMario")
    for h in homes:
        f = h / ("pm_3ds_%s.3dsx" % lane)
        if f.exists():
            f.unlink()
    for v in ("pm3ds-src-", "pm3ds-build-", "pm3ds-work-"):
        try:
            subprocess.run(["docker", "volume", "rm", v + lane], capture_output=True, timeout=120)
        except (OSError, subprocess.SubprocessError):
            pass


BASE_LOCK_STALE_S = 2 * 3600  # last guard: a base lock this old is removed once, even with a pid that still runs
BASE_LOCK_WAIT_S = 40 * 60  # a waiting run gives up after this
BASE_LOCK_NOTE_S = 60  # a waiting run prints the holder once, then again every this many s


def pid_alive(pid):
    """True when process pid runs. Windows: OpenProcess, then GetExitCodeProcess = STILL_ACTIVE (259); access denied means it
    exists. A dead pid or pid <= 0 gives False."""
    if pid <= 0:
        return False
    if os.name == "nt":
        import ctypes
        from ctypes import wintypes
        k = ctypes.WinDLL("kernel32", use_last_error=True)
        k.OpenProcess.restype = wintypes.HANDLE
        h = k.OpenProcess(0x1000, False, pid)  # PROCESS_QUERY_LIMITED_INFORMATION
        if not h:
            return ctypes.get_last_error() == 5  # ERROR_ACCESS_DENIED
        try:
            code = wintypes.DWORD()
            if not k.GetExitCodeProcess(h, ctypes.byref(code)):
                return True
            return code.value == 259  # STILL_ACTIVE
        finally:
            k.CloseHandle(h)
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    return True


def base_lock_holder(lk):
    """(pid, since) read from a lock file "pid <p> since <t>". pid is None when the text does not parse (the file is
    empty while its writer is still writing it)."""
    try:
        txt = lk.read_text().strip()
    except OSError:
        return None, ""
    m = re.match(r"pid (\d+) since (\S+)", txt)
    if not m:
        return None, txt
    return int(m.group(1)), m.group(2)


def base_lock_take(commit):
    """Takes the build lock <store>/<commit>.lock (O_EXCL, holder pid and time inside). Two runs on one commit share the
    lane base_<short> and its docker volumes (tar "Cannot open", "File exists"), so the second waits. A lock whose holder
    pid is dead is removed at once. A live holder: the wait is printed once, then every BASE_LOCK_NOTE_S s. Returns the lock
    path, or None after BASE_LOCK_WAIT_S."""
    lk = store_root() / (commit + ".lock")
    lk.parent.mkdir(parents=True, exist_ok=True)
    waited, stale_done = 0, False
    while True:
        try:
            fd = os.open(str(lk), os.O_CREAT | os.O_EXCL | os.O_WRONLY)
        except FileExistsError:
            try:
                age = time.time() - lk.stat().st_mtime
            except OSError:
                continue  # released between the two calls
            pid, since = base_lock_holder(lk)
            if pid is not None and not pid_alive(pid):
                try:
                    lk.unlink()
                    print("base %s: lock of dead pid %d (since %s) removed" % (commit[:9], pid, since))
                    continue
                except OSError:
                    pass  # not removable now: the wait below goes on
            if age > BASE_LOCK_STALE_S and not stale_done:
                stale_done = True
                print("base %s: lock older than 2 h, removed; retry" % commit[:9])
                try:
                    lk.unlink()
                except OSError:
                    pass
                continue
            if waited >= BASE_LOCK_WAIT_S:
                return None
            if waited % BASE_LOCK_NOTE_S == 0:
                print("base lock %s held by pid %s since %s, waiting" % (commit[:9], pid, since))
            time.sleep(10)
            waited += 10
            continue
        with os.fdopen(fd, "w") as f:
            f.write("pid %d since %s\n" % (os.getpid(), now_iso()))
        return lk


def base_build_run(bds, commit, row):
    """Builds commit once as lane base_<short> (scratch_build: the committed tree, the main folder's user files), runs the benches
    on it and stores their shots. The scratch folder, the lane and its copies are removed at the end. Under the per-commit lock:
    when another run has stored the shots meanwhile, nothing is built."""
    short = commit[:9]
    lane = "base_" + short  # lane names are letters, digits and _ (lane_problem)
    scratch = REPO / "build3ds" / lane
    lane_dir = REPO / "build3ds" / ("lane-" + lane)
    gitdir = subprocess.check_output(["git", "rev-parse", "--absolute-git-dir"], cwd=REPO, text=True).strip()
    src3dsx = scratch / "build3ds" / ("lane-" + lane) / "pm_3ds.3dsx"
    lk = base_lock_take(commit)
    if lk is None:
        print("base %s: lock still held after 40 min. Nothing stored." % short)
        return 6
    try:
        if all(stored(commit, bd["name"], drop=True) for bd in bds):  # TOOLDET10: the base command writes the base
            print("base stored by another run: %s" % short)
            return 0
        try:
            rc, build_no = basebin_build(commit, gitdir, scratch, lane, row, src3dsx)
            if rc != 0:
                print("base %s: build.sh exit %d. Nothing stored." % (short, rc))
                return rc
            if not src3dsx.exists():
                print("base %s: no %s after the build. Nothing stored." % (short, posix(src3dsx)))
                return 5
            lane_dir.mkdir(parents=True, exist_ok=True)
            fresh_copy(src3dsx, lane_dir / "pm_3ds.3dsx")  # BASESLOT
            if src3dsx.with_name("pm_3ds.elf").exists(): fresh_copy(src3dsx.with_name("pm_3ds.elf"), lane_dir / "pm_3ds.elf")  # TOOLB7: crash symbols of a base run
            why = "base store at %s: the bench shots of the merge-base, the byte reference for cmp; no other run gives them" % short
            os.environ["PM_BENCH_DIRTY"] = "0"  # a commit archive: dirty false
            try:
                return base_run(bds, commit, build_no, row, lane, "base " + short, why)
            finally:
                os.environ.pop("PM_BENCH_DIRTY", None)
        finally:
            keep = REPO / "build3ds" / "out"  # TOOLB7: a base run's crash evidence outlives the lane folder
            if (lane_dir / "last_crash.txt").exists():
                keep.mkdir(parents=True, exist_ok=True)
                shutil.copy2(lane_dir / "last_crash.txt", keep / ("base_%s_last_crash.txt" % short))
                if (lane_dir / "pm_3ds.elf").exists(): shutil.copy2(lane_dir / "pm_3ds.elf", keep / ("base_%s_pm_3ds.elf" % short))
                print("base %s: crash evidence kept in %s" % (short, posix(keep)))
            shutil.rmtree(lane_dir, ignore_errors=True)
            shutil.rmtree(scratch, ignore_errors=True)
            drop_base_lane(lane, bds)
    finally:
        try:
            lk.unlink()
        except OSError:
            pass


def fresh_copy(src, dst):
    """BASESLOT: copy2 over an existing dst fails when dst is read-only: a store entry keeps the mode of its source, and the
    copy keeps it too (a second copy into the same lane folder: PermissionError). dst is removed first (its folder is ours)."""
    Path(dst).unlink(missing_ok=True)
    shutil.copy2(src, dst)


def basebin_build(commit, gitdir, scratch, lane, row, src3dsx):
    """BASEBIN: the base build of commit. From the basebin store when an entry of its content key passes its check (no build),
    else scratch_build, then the 3dsx, the elf and the build number go into the store. Returns (rc, build number); src3dsx and
    pm_3ds.elf next to it hold the build."""
    ent = bb.get(basebin_root(), basebin_key(commit))
    if ent:
        src3dsx.parent.mkdir(parents=True, exist_ok=True)
        fresh_copy(ent / "pm_3ds.3dsx", src3dsx)  # BASESLOT
        fresh_copy(ent / "pm_3ds.elf", src3dsx.with_name("pm_3ds.elf"))
        print("base %s: build from the basebin store (entry %s), no build" % (commit[:9], ent.name))
        return 0, int((ent / "build_no.txt").read_text(encoding="utf-8").strip())
    rc, build_no = scratch_build(commit, gitdir, scratch, lane, row)
    if rc == 0 and build_no is not None and src3dsx.exists():
        meta = src3dsx.with_name("build_no.txt")
        meta.write_text(str(build_no), encoding="utf-8")
        cfile = src3dsx.with_name("commit.txt")
        cfile.write_text(commit, encoding="utf-8")
        _KEYS.pop(commit, None)  # build.sh ran docker build: the key reads the image ids after the build
        e = bb.put(basebin_root(), basebin_key(commit), {"pm_3ds.3dsx": src3dsx, "pm_3ds.elf": src3dsx.with_name("pm_3ds.elf"),
                                                       "build_no.txt": meta, "commit.txt": cfile}, BASEBIN_KEEP)
        print("base %s: build stored in basebin (entry %s)" % (commit[:9], e.name if e else "none"))
    return rc, build_no


def base_lane_paths(commit):
    """(lane, scratch folder, lane folder, git dir, scratch 3dsx) of the base lane of commit (base_build_run layout)."""
    lane = "base_" + commit[:9]
    scratch = REPO / "build3ds" / lane
    gitdir = subprocess.check_output(["git", "rev-parse", "--absolute-git-dir"], cwd=REPO, text=True).strip()
    return lane, scratch, REPO / "build3ds" / ("lane-" + lane), gitdir, scratch / "build3ds" / ("lane-" + lane) / "pm_3ds.3dsx"


def base_prebuild(a):
    """BASEBIN: puts the base build of the merge-base (or --commit) into the basebin store. No Azahar run."""
    commit = base_commit(a.commit)
    if not commit:
        print("no base commit (the merge-base of HEAD with main, or --commit %s is unknown). Nothing was built." % a.commit)
        return 5
    lane, scratch, lane_dir, gitdir, src3dsx = base_lane_paths(commit)
    lk = base_lock_take(commit)
    if lk is None:
        print("base %s: lock still held after 40 min. Nothing built." % commit[:9])
        return 6
    try:
        rc, build_no = basebin_build(commit, gitdir, scratch, lane, a.row, src3dsx)
        print("basebin %s: %s" % (commit[:9], ("ready, build %s" % build_no) if rc == 0 else ("build.sh exit %d" % rc)))
        return rc
    finally:
        shutil.rmtree(lane_dir, ignore_errors=True)
        shutil.rmtree(scratch, ignore_errors=True)
        drop_base_lane(lane, [])
        try:
            lk.unlink()
        except OSError:
            pass


def base_check(a):
    """Cachecheck (cache safety rule 5; POSTASYNC split). 1 (always): every basebin entry whose content key changed is removed.
    2 (--cold): the entry of --commit (else one random entry) is rebuilt cold (PM_CACHE=off: no cache, no ccache) and its 3dsx
    bytes are compared; a difference removes the entry. 3 (--shots): one random stored bench of a commit with a basebin entry
    runs again (2 Azahar starts) and its shots are compared with the stored ones."""
    import random
    root = basebin_root()
    ents = sorted(p for p in root.glob("*/commit.txt")) if root.is_dir() else []
    live = []
    for c in ents:
        try:
            commit = c.read_text(encoding="utf-8").strip()
        except FileNotFoundError:
            continue  # another lane removed this entry between the glob and the read
        if c.parent.name != bb.entry_dir(root, basebin_key(commit)).name:
            print("cachecheck basebin %s: key changed (stale), removed" % commit[:9])
            shutil.rmtree(c.parent, ignore_errors=True)
        else:
            live.append(commit)
    print("cachecheck basebin: %d entries with a current key" % len(live))
    if a.cold:
        rc = base_check_cold(a, root, live, random)
        if rc:
            return rc
    if a.shots:
        return base_check_shots(a, live, random)
    return 0


def base_check_cold(a, root, live, random):
    """base --check --cold: the cold rebuild of one basebin entry (--commit, else a random one) must have the same 3dsx bytes."""
    REPRO = "5f0da7a0fc"  # VOLGEN 1: the first build.sh without a time tag in a PM_BUILD_REV build number
    rep = [c for c in live if subprocess.run(["git", "merge-base", "--is-ancestor", REPRO, c], cwd=REPO).returncode == 0]
    if len(rep) < len(live):
        print("cachecheck basebin: %d entries are older than VOLGEN 1 (time tag in the build number): no byte check" % (len(live) - len(rep)))
    if a.commit:
        commit = base_commit(a.commit)
        if commit not in rep:
            print("CACHECHECK FAIL basebin %s: no entry of this commit to rebuild (run base --prebuild --commit first)" % (commit or a.commit)[:9])
            return 1
    elif not rep:
        print("cachecheck basebin: no entry to check")
        return 0
    else:
        commit = random.choice(rep)
    ent = bb.get(root, basebin_key(commit))
    if ent is None:
        print("CACHECHECK FAIL basebin %s: the entry failed its check (removed)" % commit[:9])
        return 1
    lane, scratch, lane_dir, gitdir, src3dsx = base_lane_paths(commit)
    lk = base_lock_take(commit)
    if lk is None:
        print("cachecheck basebin %s: base lock held after 40 min" % commit[:9])
        return 6
    os.environ["PM_CACHE"] = "off"
    same = False
    gone = False  # BBRACE: a parallel run may remove the entry after bb.get; that is not a cache fault
    try:
        rc, _bn = scratch_build(commit, gitdir, scratch, lane, a.row)
        if not (ent / "pm_3ds.3dsx").is_file():
            gone = True
        else:
            try:
                same = rc == 0 and src3dsx.exists() and bb.sha1_file(src3dsx) == bb.sha1_file(ent / "pm_3ds.3dsx")
            except FileNotFoundError:
                gone = True
    finally:
        os.environ.pop("PM_CACHE", None)
        shutil.rmtree(scratch, ignore_errors=True)
        drop_base_lane(lane, [])
        shutil.rmtree(lane_dir, ignore_errors=True)
        try:
            lk.unlink()
        except OSError:
            pass
    if gone:
        print("cachecheck basebin %s: entry removed by a parallel run, skipped" % commit[:9])
        return 0
    if not same:
        print("CACHECHECK FAIL basebin %s: a cold build differs from the entry (build.sh exit %d), entry removed" % (commit[:9], rc))
        shutil.rmtree(ent, ignore_errors=True)
        return 1
    print("cachecheck basebin %s ok: a cold build has the same 3dsx bytes" % commit[:9])
    return 0


def base_check_shots(a, live, random):
    """base --check --shots: one random stored bench of a commit with a basebin entry runs again; its shots must be equal."""
    idx = load_index()["commits"]
    # BASEKEEP2: the candidates are read with stored_why (no removal): stored() here removed the entries of row benches (FACT
    # build3ds/out/post_merge_f1216481d1.txt:8978, entself_fx_drec at b514cebcd). CHECK_PURE False is the seeded fault.
    check = (lambda c, b: not stored_why(c, b)) if CHECK_PURE else (lambda c, b: stored(c, b, drop=True))  # BASECHK: the seeded fault removes as the old check did
    cands = [(c, b) for c in live for b in (idx.get(c) or {}).get("benches", []) if check(c, b)]
    if not cands:
        print("cachecheck shots: no stored bench of a commit with a basebin entry")
        return 0
    ad = [x for x in cands if "adopted_from" in json.loads((store_root() / x[0] / x[1] / "meta.json").read_text(encoding="utf-8"))]  # BASEREUSE
    commit, b = random.choice(ad or cands)  # BASEREUSE: an adopted entry first
    old = store_root() / commit / b
    keep = store_root() / commit / (b + ".chk.%d" % os.getpid())
    shutil.rmtree(keep, ignore_errors=True)
    shutil.copytree(old, keep)
    drop_stored(commit, b)
    try:
        rc = base_build_run([bench_def(b)], commit, a.row)
        new = rc == 0 and stored(commit, b, drop=True)
        diff = shots_diff(str(keep), str(old)) if new else "the new run was not stored (rc %d)" % rc
        if not new and RESTORE_KEPT:  # BASEKEEP2: the checked entry was valid: it goes back (RESTORE_KEPT False is the seeded fault)
            shutil.rmtree(old, ignore_errors=True)
            os.rename(keep, old)
            index_add(commit, b)
            print("cachecheck shots %s %s: the stored entry is kept" % (b, commit[:9]))
    finally:
        shutil.rmtree(keep, ignore_errors=True)
    if diff:
        print("CACHECHECK FAIL shots %s %s: %s" % (b, commit[:9], diff))
        return 1
    print("cachecheck shots %s %s ok: a new run has the same shots" % (b, commit[:9]))
    return 0


def base_drop(a):
    """Removes the stored shots of bench at commit (store folder and its index.json entry). Nothing else is touched."""
    commit = base_commit(a.commit)
    if not commit:
        print("no base commit (the merge-base of HEAD with main, or --commit %s is unknown). Nothing was dropped." % a.commit)
        return 5
    d = store_root() / commit / a.bench
    if not drop_stored(commit, a.bench):
        print("base %s at %s: not stored. Nothing dropped." % (a.bench, commit[:9]))
        return 0
    print("base %s at %s: dropped. Store folder %s removed." % (a.bench, commit[:9], posix(d)))
    return 0


def base_row_of(a):
    """TOOLFIX: the budget row of a base run is --row, else PM_ROW, else the worktree folder build3ds/wt/<row> of this
    tool, else the shared BASE_ROW (only a run from the main folder)."""
    if a.row:
        return a.row
    if os.environ.get("PM_ROW"):
        return os.environ["PM_ROW"]
    parts = Path(__file__).resolve().parts
    if "wt" in parts:
        i = len(parts) - 1 - parts[::-1].index("wt")
        if i + 1 < len(parts):
            return parts[i + 1]
    return BASE_ROW


def cmd_base(a):
    a.row = base_row_of(a)
    if a.adopt:  # BASEREUSE
        return base_adopt(a)  # BASEREUSE
    if a.fill:
        return base_fill(a)
    if a.prebuild:
        return base_prebuild(a)
    if a.check:
        return base_check(a)
    if a.drop:
        if not a.bench:
            print("base --drop needs a bench name. Nothing was dropped.")
            return 5
        return base_drop(a)
    names = [n for n in (a.bench or "").split(",") if n]
    bds = [bench_def(n) for n in names]
    if not names or any(not bd or not bd["kind"].startswith("azahar") or not bd.get("scenario") for bd in bds):
        print("base needs Azahar benches (azahar_pic, azahar_stream) with a scenario, or --fill. Nothing was built.")
        return 5
    commit = base_commit(a.commit)
    if not commit:
        print("no base commit (the merge-base of HEAD with main, or --commit %s is unknown). Nothing was built." % a.commit)
        return 5
    todo = []
    for bd in bds:
        if stored(commit, bd["name"], drop=True) or base_alias(commit, bd["name"]):  # BASEREUSE: an alias copy counts as stored
            n = len(shot_names(store_root() / commit / bd["name"]))
            print("base %s at %s: stored, %d shots at %s. No build, no run." % (bd["name"], commit[:9], n, store_root() / commit / bd["name"]))
        else:
            todo.append(bd)
    if not todo:
        return 0
    print("base %s at %s: not stored. One base build of that commit (lane base_%s), then the runs." % (
        ",".join(bd["name"] for bd in todo), commit[:9], commit[:9]))
    return base_build_run(todo, commit, a.row)


def base_fill(a):
    """Stores the standard byte scenes of the main folder's build (build3ds/pm_3ds.3dsx). Runs in the main folder only, no build."""
    main = main_root()
    if REPO != main:
        print("base --fill stores the main folder's build: run it in %s. Nothing was run." % posix(main))
        return 5
    if git_dirty():
        print("base --fill: the main folder has tracked changes, so its build is not a commit. Nothing was run.")
        return 5
    bld, hcommit = header_build()
    if bld is None:
        print("base --fill: no build header for build3ds/pm_3ds.3dsx. Nothing was run.")
        return 5
    head = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=REPO, text=True).strip()
    if not same_commit(hcommit, head):
        stale = build_stale("")  # TOOLB8: a docs-only commit keeps the build key; build.sh skips and keeps the old header (build.sh:141-150)
        if stale:
            print("base --fill: build3ds/pm_3ds.3dsx is build %d git %s, main HEAD is %s, and %s. Nothing was run." % (bld, hcommit, head[:9], stale))
            return 5
        print("base --fill: build %d git %s has the build inputs of HEAD %s (same build key): stored under HEAD." % (bld, hcommit, head[:9]))
    todo = [n for n in BASE_FILL if not stored(head, n, drop=True)]
    if not todo:
        print("base --fill: the %d standard stores are at %s already. No run." % (len(BASE_FILL), head[:9]))
        return 0
    bds = [bench_def(n) for n in todo]
    why = "base --fill: standard byte scenes of main build %d at %s, the stored reference for cmp" % (bld, head[:9])
    return base_run(bds, head, bld, a.row, "", "base fill " + head[:9], why)


def ppm_read(path):
    """(width, height, RGB bytes) of a binary P6 PPM file."""
    data = Path(path).read_bytes()
    if data[:2] != b"P6":
        raise ValueError("%s is not a binary PPM (P6)" % path)
    vals, i = [], 2
    while len(vals) < 3:
        c = data[i:i + 1]
        if c == b"#":
            i = data.index(b"\n", i) + 1
        elif c and c in b" \t\r\n":
            i += 1
        else:
            j = i
            while data[j:j + 1] and data[j:j + 1] not in b" \t\r\n":
                j += 1
            vals.append(int(data[i:j]))
            i = j
    w, h, _maxv = vals
    i += 1  # one whitespace byte after maxval
    return w, h, data[i:i + w * h * 3]


def write_png(path, w, h, rgb):
    raw = b"".join(b"\x00" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))

    def chunk(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                           + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def compare_ppm(base_path, row_path, png_path):
    """None when the two PPM files are byte-equal. Else {"px": differing pixels, "bbox": (x0, y0, x1, y1)} and png_path is
    written (the base shot dimmed, the differing pixels red). {"size": text} when the sizes differ (no PNG).
    png_path None: no PNG (BASEKEEP)."""
    bw, bh, bp = ppm_read(base_path)
    rw, rh, rp = ppm_read(row_path)
    if (bw, bh) != (rw, rh):
        return {"size": "%dx%d, base %dx%d" % (rw, rh, bw, bh)}
    if bp == rp:
        return None
    out = bytearray(len(bp))
    n, x0, y0, x1, y1 = 0, bw, bh, -1, -1
    for p in range(bw * bh):
        o = p * 3
        if bp[o:o + 3] != rp[o:o + 3]:
            n += 1
            x, y = p % bw, p // bw
            x0, x1, y0, y1 = min(x0, x), max(x1, x), min(y0, y), max(y1, y)
            out[o:o + 3] = b"\xff\x00\x00"
        else:
            out[o:o + 3] = bytes(v // 3 for v in bp[o:o + 3])
    if png_path is not None:
        write_png(png_path, bw, bh, bytes(out))
    return {"px": n, "bbox": (x0, y0, x1, y1)}


def row_shots_run(bench, row):
    """The newest run record of bench under row whose shot folder holds shots (the row's last shots), else None."""
    best = None
    for r in read_runs():
        sp = r.get("shot_path")
        if r.get("bench") == bench and r.get("row") == row and sp and Path(sp).is_dir() and shot_names(sp):
            best = r
    return best


def expect_check(log_text, seq, word):
    """MCOPY1: the expected-diff rule. seq: the first DIFF draw seq of drec.txt. Its frame F is that of the last log line `drec frame <F> seq <S>`
    with S <= seq. (ok, F, m): ok when the log has a marker `<word> f<m>` with m <= F (m the first such marker), else m None."""
    import re
    frame = None
    for m in re.finditer(r"drec frame (\d+) seq (\d+)", log_text):
        if int(m.group(2)) <= int(seq): frame = int(m.group(1))
    if frame is None: return False, None, None
    ms = [int(m.group(1)) for m in re.finditer(r"\b%s f(\d+)" % re.escape(word), log_text)]
    if not ms: return False, frame, None
    mm = min(ms)
    return mm <= frame, frame, mm


def cmd_selftest_key(a):
    """DETDROP: the base key of a plain run and of a PM_DEBUG_ADD run differ, two debug switches differ, and the plain key is the same again after the switch is removed."""
    commit = base_commit(None) or "none"
    saved = os.environ.pop("PM_DEBUG_ADD", None)
    try:
        k_plain = shots_key(commit, "mac02_thouse_det")
        os.environ["PM_DEBUG_ADD"] = "drec=220:1"
        k_drec = shots_key(commit, "mac02_thouse_det")
        os.environ["PM_DEBUG_ADD"] = "drec=231:1"
        k_drec2 = shots_key(commit, "mac02_thouse_det")
        del os.environ["PM_DEBUG_ADD"]
        k_again = shots_key(commit, "mac02_thouse_det")
    finally:
        os.environ.pop("PM_DEBUG_ADD", None)
        if saved is not None: os.environ["PM_DEBUG_ADD"] = saved
    ok = k_plain != k_drec and k_drec != k_drec2 and k_plain == k_again and "debug add" not in k_plain and "debug add drec=220:1" in k_drec
    print("selftest-key plain %s drec220 %s drec231 %s" % (bb.sha1_bytes(k_plain.encode("utf-8"))[:12], bb.sha1_bytes(k_drec.encode("utf-8"))[:12], bb.sha1_bytes(k_drec2.encode("utf-8"))[:12]))
    print("selftest-key %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


def cmd_selftest_expect(a):
    import tempfile
    log = "#1 drec frame 200 seq 0\n#2 drec frame 201 seq 2\n"
    ok = True
    for name, extra, want in (("marker f201", "#3 mmiss f201\n", True), ("marker f202", "#3 mmiss f202\n", False), ("no marker", "", False)):
        with tempfile.TemporaryDirectory() as td:
            da, db = Path(td) / "a.txt", Path(td) / "b.txt"
            da.write_text("draw 0\nx 1\ndraw 1\nx 2\ndraw 2\nx 3\n", encoding="utf-8"); db.write_text("draw 0\nx 1\ndraw 1\nx 2\ndraw 2\nx 4\n", encoding="utf-8")
            fb, lines = drec_cmp(da, db)
            seq = lines[0].split("draw ")[1].split(" ")[0]
            got, f, m = expect_check(log + extra, seq, "mmiss")
        good = fb == 1 and seq == "2" and got == want
        print("%s: first DIFF draw %s frame %s marker %s -> %s (want %s) %s" % (name, seq, f, m, "PASS" if got else "FAIL", "PASS" if want else "FAIL", "ok" if good else "SELFTEST FAULT"))
        ok = ok and good
    print("selftest-expect %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


def cmd_cmp(a):
    bd = bench_def(a.bench)
    if not bd or not bd["kind"].startswith("azahar"):
        print("cmp needs an Azahar bench. Nothing was compared.")
        return 5
    commit = base_commit(a.commit)
    if not commit:
        print("no base commit (the merge-base of HEAD with main, or --commit %s is unknown). Nothing was compared." % a.commit)
        return 5
    rr = row_shots_run(a.bench, a.row)
    # AZTFAST: bench.py run found the build stale during this run. Checked before the base, so a void run never touches the store.
    if rr is not None and (Path(rr["shot_path"]) / "STALE.txt").exists():
        print("cmp %s: the row run is void: %s" % (a.bench, (Path(rr["shot_path"]) / "STALE.txt").read_text(encoding="utf-8").strip()))
        return 5
    if not stored(commit, a.bench) and not base_alias(commit, a.bench):  # BASEREUSE
        print("no stored base of %s at %s. Run: bench.py base %s" % (a.bench, commit[:9], a.bench))
        return 5
    if rr is None:
        print("no run of %s under row %s with shots. Run the bench first." % (a.bench, a.row))
        return 5
    base_dir, row_dir = store_root() / commit / a.bench, Path(rr["shot_path"])
    base_names = shot_names(base_dir)
    row_names = shot_names(row_dir)
    out = REPO / "build3ds" / "basecmp" / a.row / a.bench
    print("cmp %s: row %s run at commit %s build %s, base %s (%d shots)" % (
        a.bench, a.row, (rr.get("commit") or "?")[:9], rr.get("build_no"), commit[:9], len(base_names)))
    fz = frozen(rr)  # TOOLDET6: a frozen row run is a tool fault: no compare
    if fz:
        print("cmp %s: TOOL FAULT: the row run is %s. Run it again." % (a.bench, fz))
        return 3
    if rr.get("warm") == 0: print("cmp %s: the row run was a cold start (warm 0); the base is two warm runs. Run the bench once more (the slot keeps its Azahar: warm), then cmp." % a.bench); return 1  # TOOLB9
    equal, bad = 0, 0
    exp_pass, bad_drec = False, 0
    for n in base_names:
        if n not in row_names:
            print("  %s missing in the row run" % n)
            bad += 1
            continue
        if n == "gst.txt":  # DO0: one line per drec draw, the first DIFF names its seq
            fb, lines = gst_cmp(base_dir / n, row_dir / n)
            print("\n".join(lines))
            bad += fb
            if fb == 0:
                equal += 1
            continue
        if n == "drec.txt":
            fb, lines = drec_cmp(base_dir / n, row_dir / n)
            print("\n".join(lines))
            if fb and getattr(a, "expect", None) and "DIFF line" in lines[0]:  # MCOPY1: expected-diff rule
                seq = lines[0].split("draw ")[1].split(" ")[0]
                lg = REPO / "build3ds" / "azt" / "logs" / (a.bench + ".txt")
                okx, fr, mm = expect_check(lg.read_text(encoding="utf-8", errors="replace") if lg.exists() else "", seq, a.expect)
                if okx:
                    exp_pass = True
                    print("expected-diff PASS %s draw %s frame %s marker f%s" % (a.bench, seq, fr, mm))
                    continue
                print("expected-diff FAIL %s draw %s frame %s marker %s" % (a.bench, seq, fr, "none" if mm is None else "f%d" % mm))
            bad += fb
            if fb == 0:
                equal += 1
            continue
        if n == "fhash.txt":
            fb, lines = fhash_cmp(base_dir / n, row_dir / n)
            print("\n".join(lines))
            bad += fb
            if fb == 0:
                equal += 1
            continue
        res = compare_ppm(base_dir / n, row_dir / n, out / ("diff_" + n[:-4] + ".png"))
        if res is None:
            equal += 1
            print("  %s equal" % n)
        elif "size" in res:
            print("  %s SIZE %s" % (n, res["size"]))
            bad += 1
        else:
            x0, y0, x1, y1 = res["bbox"]
            print("  %s DIFF %d px bbox x %d..%d y %d..%d, diff %s" % (n, res["px"], x0, x1, y0, y1, posix(out / ("diff_" + n[:-4] + ".png"))))
            bad += 1
    for n in row_names:
        if n not in base_names and n != "gst.txt":  # DO0: the base has no gst.txt (the page: not compared)
            print("  %s extra (not in base)" % n)
            bad += 1
    print("%d/%d byte-equal" % (equal, len(base_names)))
    if exp_pass:  # other shot diffs pass only with the drec expected-diff PASS
        return 2  # MCOPY1: expected-diff PASS, no cmppass record (not a byte-equal pass)
    if bad:
        for c in stored_matches(a.bench, row_dir):
            print("row shots equal stored base %s" % c[:9])
    ok = bad == 0 and equal == len(base_names) and bool(base_names)  # BASEREUSE
    cmppass_put(a.row, a.bench, commit, rr, ok)  # BASEREUSE
    return 0 if ok else 1  # BASEREUSE


def stored_matches(bench, row_dir):
    """The commits whose stored base of bench holds shots byte-equal to the shots of row_dir (every shot, same names)."""
    rn = shot_names(row_dir)
    out = []
    if not rn:
        return out
    for meta in sorted(store_root().glob("*/%s/meta.json" % bench)):
        d = meta.parent
        if shot_names(d) == rn and all(md5_of(d / n) == md5_of(Path(row_dir) / n) for n in rn):
            out.append(d.parent.name)
    return out


def same_commit(a, b):
    """True when two commit ids (full or short, at least 7 characters) name the same commit."""
    return bool(a) and bool(b) and len(min(a, b, key=len)) >= 7 and (a.startswith(b) or b.startswith(a))


def cmd_ingest(a):
    host = norm_host(a.host)
    if host not in HOSTS:
        print("host must be one of %s (got %s)" % (", ".join(HOSTS), a.host))
        return 5
    p = Path(a.log)
    if not p.exists():
        print("no such log: %s" % a.log)
        return 5
    text = p.read_text(encoding="utf-8", errors="replace")
    if host in ("o3ds", "n3ds"):
        # A console log with a boot line is the binary that wrote it: a different --build or --commit is refused, nothing is written.
        lb, lc = log_build(text)
        if lb is not None:
            bad = []
            if a.build is not None and a.build != lb:
                bad.append("--build %s" % a.build)
            if a.commit and not same_commit(a.commit, lc):
                bad.append("--commit %s" % a.commit)
            if bad:
                print("ERROR: %s boot line is build %d git %s, %s differs. Nothing written." % (a.log, lb, lc, " and ".join(bad)))
                return 5
    b, c = resolve_build(p, text, a.build, a.commit, host)
    speed = a.speed or ("unknown" if host == "azahar" else "normal")
    dv = os.environ.get("PM_BENCH_DIRTY")  # set by build-at (lane build of a commit: dirty false)
    return ingest_file(p, a.bench, host, b, c, a.row, a.label, "imported", a.note, None, [], device=a.device or device_note(host), speed=speed,
                       dirty=None if dv is None else dv == "1")


def cmd_ingest_last(a):
    p = Path(a.log)
    if not p.exists():
        print("no log at %s. Nothing ingested." % a.log)
        return 0
    s = a.scenario
    want = [n.strip() for n in os.environ.get("PM_BENCH_NAMES", "").split(",") if n.strip()]  # TOOLB5: the bench that started the run
    cands = [b for b in load_defs()["benches"] if b.get("scenario") == s and b["kind"].startswith("azahar")]
    bd = next((b for b in cands if b["name"] in want), None) or (cands[0] if cands else None)
    bench = bd["name"] if bd else "adhoc:" + s
    text = p.read_text(encoding="utf-8", errors="replace")
    b, c = resolve_build(p, text, a.build, a.commit, "azahar")
    result = "log_pass" if a.rc == 0 else ("broken" if a.rc == 10 else "fail:%d" % a.rc) # AZT11-5: rc 10 = no until line in the cap (broken, not a code fail)
    stale_ = shot_stale_seqs(text)  # TOOLDET11: a readback equal to the last shot while the frame drew is a tool fault: the record is tool:stale (not compared), cmd_run retries it
    if result == "log_pass" and stale_:
        result = "tool:stale"
        print("tool fault: shot stale in %s, seqs %s. The run is recorded as tool:stale and not compared." % (p, ",".join(str(x) for x in stale_)))
    note = "picture: a person reads the shot" if bd and bd["kind"] == "azahar_pic" else ""
    shot = a.shots or str(SHOTS / s / (os.environ.get("PM_LANE") or "main"))  # SHOTLANE: per scenario and build
    ingest_fhash(bd, p, shot)  # FRAMEHASH4: before snap_shots, so the base copy holds fhash.txt
    shot = snap_shots(shot, s, p) or shot  # BASEVERIFY: a base list's run keeps its own shot copy (PM_BASE_SNAP)
    if Path(shot).is_dir() and shot_names(Path(shot)):  # TOOLDET10: this run's log beside its shots: frozen() and shot_zero_lines read it (the lane log and azt/logs are not this run's later)
        shutil.copy2(p, str(shot) + ".log")
    dv = os.environ.get("PM_BENCH_DIRTY")
    lb, _ = log_build(text)
    if a.build is not None and lb is not None and lb != a.build:  # BF-4: the boot line is not the build that was run
        print("ERROR: %s: boot line build %d, the build run was %d (build-at). Nothing ingested." % (p, lb, a.build))
        return 1
    return ingest_file(p, bench, "azahar", b, c, a.row, a.label or s, result, note, shot, [], device=DEVICE["azahar"],
                       kind=bd["kind"] if bd else "adhoc", speed=a.speed, frame_limit=a.frame_limit,
                       timing={"wall_s": a.wall_s, "until_s": a.until_s, "end_after_until_s": a.end_after_until_s,
                               "wait_s": a.wait_s, "boot_s": a.boot_s},
                       dirty=None if dv is None else dv == "1", warm=a.warm)


def tour_group(run_id):
    """The map records of the tour that run_id belongs to (same log and ingest time), by tour_idx. (None, None) when run_id is not a tour window."""
    recs = read_runs()
    me = next((r for r in recs if r["run_id"] == run_id), None)
    if me is None or not any("tour_idx" in w for w in me.get("windows", [])):
        return None, None
    rows = [r for r in recs if r.get("log_path") == me.get("log_path") and r.get("ts") == me.get("ts")
            and any("tour_idx" in w for w in r.get("windows", []))]
    rows.sort(key=lambda r: r["windows"][0]["tour_idx"])
    return me, rows


def tour_rank(r):
    """Sort key of a map record, slowest first: ft_ms then o34 (plan_tours.md). wk and gbi are columns only."""
    m = r.get("run", {})
    return (-(m.get("ft_ms") or 0.0), -(m.get("o34") or 0.0))


def tour_area(r):
    """Area of a map record: the map prefix before the first `_` (mac_00 is mac)."""
    return r["windows"][0]["map"].split("_")[0]


def cmd_tour_report(a):
    """One row per map of the tour that run_id belongs to, ranked by tour_rank (ft_ms, then o34). o34% = o34 over the clean frames of the window (wsize)."""
    me, rows = tour_group(a.run_id)
    if me is None:
        print("run %d is not a tour window (no tour_idx)" % a.run_id)
        return 4
    print("tour-report run %d: %s build %s commit %s, %d map windows (log %s)" % (
        a.run_id, me["bench"], me.get("build_no"), me.get("commit"), len(rows), me.get("log_path")))
    print("%3s %-3s %-16s %-14s %6s %6s %6s %6s %6s %6s %5s" % ("#", "run", "map", "entry", "ft_ms", "wk", "o34", "o34%", "gbi", "draws", "tris"))
    for r in sorted(rows, key=tour_rank):
        m, w = r.get("run", {}), r["windows"][0]
        clean = w.get("wsize") or 0
        o34 = m.get("o34") or 0.0
        share = 100.0 * o34 / clean if clean else 0.0
        print("%3d %-3d %-16s %-14s %6.2f %6.2f %6.2f %5.1f%% %6.2f %6.0f %5.0f" % (
            w["tour_idx"], r["run_id"], w["map"], "e%s" % w["entry"], m.get("ft_ms") or 0.0, m.get("wk") or 0.0, o34, share,
            m.get("gbi") or 0.0, m.get("draws") or 0.0, m.get("tris") or 0.0))
    return 0


TOURS = REPO / "3ds" / "tours"
CURATED = TOURS / "curated.txt"


def spot_order():
    """spots.txt tokens (map:entry@x:y:z, or map:0 without a spot), one per map, in gAreas order (POS1)."""
    res = []
    for line in open(TOURS / "spots.txt", encoding="utf-8"):
        s = line.split("#", 1)[0].strip()
        if s:
            res.append(s.split()[0])
    return res


def spot_scores():
    """map -> score of its spot, from spots_report.txt (POS1). A map with no spot (`-` columns) is left out."""
    res = {}
    for line in open(TOURS / "spots_report.txt", encoding="utf-8"):
        f = line.split()
        if not f or f[0].startswith("#"):
            continue
        try:
            res[f[0]] = float(f[5])
        except (IndexError, ValueError):
            continue
    return res


def cmd_tour_curate(a):
    """Writes 3ds/tours/curated.txt (POS2 rule). Per area (area = map prefix, gAreas order of spots.txt) one map: an area with tour
    data takes its slowest maps (tour_rank, --per-area of them); an area without tour data takes the map with the highest spot score
    (spots_report.txt, --per-area of them). Then every tour map over --slow-ms (the top --top by tour_rank). Items in spots.txt order.
    run_id is optional (no tour run: the spot scores only). Fails, writes nothing, when an area of spots.txt has no map.
    gen_tour_lists.py compiles it (tourlist=curated)."""
    me, rows = (None, []) if a.run_id is None else tour_group(a.run_id)
    if a.run_id is not None and me is None:
        print("run %d is not a tour window (no tour_idx). Nothing written." % a.run_id)
        return 4
    order = spot_order()
    scores = spot_scores()
    tok_of = {t.split(":", 1)[0]: t for t in order}
    areas = []
    for t in order:
        ar = t.split(":", 1)[0].split("_")[0]
        if ar not in areas:
            areas.append(ar)
    ranked = sorted(rows, key=tour_rank)
    chosen = {}  # map -> (entry, why)
    for r in [r for r in ranked if (r.get("run", {}).get("ft_ms") or 0.0) > a.slow_ms][:a.top]:
        w = r["windows"][0]
        chosen[w["map"]] = (w["entry"], "slow")
    tour_areas = {tour_area(r) for r in rows}
    missing = []
    for ar in areas:
        if ar in tour_areas:
            got = [r for r in ranked if tour_area(r) == ar][:a.per_area]
            for r in got:
                w = r["windows"][0]
                chosen.setdefault(w["map"], (w["entry"], "tour"))
        else:
            cands = sorted([t.split(":", 1)[0] for t in order if t.split(":", 1)[0].split("_")[0] == ar and t.split(":", 1)[0] in scores],
                           key=lambda m: -scores[m])[:a.per_area]
            for m in cands:
                chosen.setdefault(m, (tok_of[m].split(":", 1)[1].split("@", 1)[0], "score %.2f" % scores[m]))
            if not cands:
                missing.append(ar)
    if missing:
        print("tour-curate: no map for area(s) %s. Nothing written." % " ".join(missing))
        return 1
    picked = []  # spots.txt order, each map once (gAreas lists kkj_26 twice)
    for t in order:
        if t.split(":", 1)[0] in chosen and t.split(":", 1)[0] not in picked:
            picked.append(t.split(":", 1)[0])
    n_area = len({m.split("_")[0] for m in picked})
    if n_area != len(areas):
        print("tour-curate: %d areas of %d have a map. Nothing written." % (n_area, len(areas)))
        return 1
    if me is None:
        src = "# source: spots_report.txt scores only (no tour run)"
    else:
        src = "# source: run %d, %s, build %s commit %s, %d map windows of the tour" % (
            a.run_id, me.get("log_path"), me.get("build_no"), me.get("commit"), len(rows))
    hdr = ["# curated tour list (tourlist=curated). One map per line, map:entry; gen_tour_lists.py compiles it into 3ds/src/pm_tour_lists.h.",
           src,
           "# rule: one map per area (area = map prefix, %d areas): the slowest tour map of an area with tour data (ft_ms, then o34), else the "
           "highest spot score (spots_report.txt). Plus every tour map over %g ms (top %d). Items in spots.txt order." % (len(areas), a.slow_ms, a.top)]
    if me is not None and me.get("host") == "azahar":
        hdr.append("# seed from Azahar tour10_det, replace after tour_full_prof" if "tour10" in (me.get("label") or "") else
                   "# source is an Azahar run: replace after tour_full_prof")
    lines = hdr + ["%s:%s  # %s" % (m, chosen[m][0], chosen[m][1]) for m in picked]
    if a.dry_run:
        print("\n".join(lines))
        return 0
    TOURS.mkdir(parents=True, exist_ok=True)
    with open(CURATED, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("tour-curate: %d areas, %d maps -> %s" % (n_area, len(picked), CURATED.relative_to(REPO)))
    return 0


def cmd_import_csv(a):
    existing = {r.get("src") for r in read_runs()}
    recs = []
    with CSV.open(newline="", encoding="utf-8") as f:
        for i, row in enumerate(csv.DictReader(f)):
            src = "perf_history.csv:%d" % (i + 2)
            if src in existing:
                continue
            bench = "toad_standing" if "mac_01 m4 sp-107" in row["scene"] else "untagged"
            run = {k: float(row[c]) for k, c in (("fps", "fps"), ("ft_ms", "ft_ms"), ("nd_ms", "nd_ms"), ("lg_ms", "lg_ms"), ("gb_ms", "gb_ms")) if row[c]}
            run["windows"] = float(row["windows"])
            host = norm_host(row["console"])
            rec = make_run(bench, "console_prof", host, None, row["commit"], "legacy_import", row["label"], "imported", row["scene"],
                           None, None, row["note"], ["legacy_import"], run, [], row["x_range"], row["z_range"],
                           device=DEVICE_O3DS_OLD if host == "o3ds" else device_note(host), date=row["date"],
                           speed="unknown" if host == "azahar" else "normal")
            rec["ts"] = row["date"] + "T00:00:00"
            rec["src"] = src
            recs.append(rec)
    if not recs:
        print("nothing to import: all rows of %s are in runs.jsonl" % CSV.name)
        return 0
    ids, _ = append_runs(recs)
    print("imported %d row(s) from %s as runs (run ids up to %d)" % (len(recs), CSV.name, max(ids)))
    return 0


def flt_of(a):
    """Area filter dict from the parsed arguments (where, spots, compare, trend)."""
    f = {}
    if getattr(a, "map", None):
        f["map"] = a.map
    for k in AREA:
        v = getattr(a, k, None)
        if v is not None:
            f[k] = int(v)
    for ax in ("x", "y", "z"):
        v = getattr(a, ax, None)
        if v:
            lo, hi = v.split("..", 1)
            f[ax] = (float(lo), float(hi))
    if getattr(a, "host", None):
        f["host"] = norm_host(a.host)
    if getattr(a, "chg", False):
        f["chg"] = True
    if getattr(a, "device", None):
        f["device"] = a.device
    if getattr(a, "disp", None):
        f["disp"] = a.disp
    return f


def add_area(x):
    x.add_argument("--map")
    for k in AREA:
        x.add_argument("--" + k, type=int)
    for ax in ("x", "y", "z"):
        x.add_argument("--" + ax, help="LO..HI; use the = form for negatives: --%s=-300..0" % ax)
    x.add_argument("--host", choices=HOSTS + tuple(HOST_ALIAS))
    x.add_argument("--chg", action="store_true")
    x.add_argument("--disp", type=disp_arg, help="display mode w<0|1>s<0|1>f<fps> (w1s0f30), - (old logs), or any. Default: the mode of the newest row")
    x.add_argument("--device", help="run device, a substring (131 = old O3DS XL, 170 = O3DS) or any. Default: the current device of the host")
    x.add_argument("--speed", choices=SPEED_CHOICES, help="turbo | normal | unknown | any (default: the bench speed; where, spots: any)")


def fmt(v, spec):
    return "-" if v is None else format(v, spec)


def area_desc(f):
    return " ".join("%s=%s" % (k, "%g..%g" % v if isinstance(v, tuple) else v) for k, v in f.items()) or "all"


def speed_arg(a, bd):
    """Speed of a query: --speed, else the bench speed (bench_defs.json). Without a bench (where, spots): any."""
    if getattr(a, "speed", None):
        return a.speed
    return "any" if bd is None else bd.get("speed", "normal")


def speed_blocks(arg, rows):
    """Speeds to print, in order. One block per speed: turbo and normal rows are never averaged together."""
    if arg != "any":
        return [arg]
    have = {r["speed"] for r in rows}
    return [s for s in SPEEDS if s in have] + sorted(s for s in have if s not in SPEEDS)


def speed_note(rs):
    fl = sorted({r.get("frame_limit") for r in rs if r.get("frame_limit") is not None})
    return "frame_limit %s" % ",".join("%g" % v for v in fl) if fl else "frame_limit -"


def where_block(rs):
    groups = collections.OrderedDict()
    for r in rs:
        groups.setdefault((r["build_no"], r["commit_hash"], r["date"], r["host"]), []).append(r)
    order = sorted(groups.items(), key=lambda kv: min(x["ts"] or "" for x in kv[1]))
    print("  %-6s %-10s %-10s %-6s %-7s %7s %6s %7s %6s %6s %6s %7s %7s" % ("build", "commit", "date", "host", "disp", "windows", "fps", "ft_ms", "nd_ms", "lg_ms", "gb_ms", "d_fps", "d_ft"))
    first = None
    for (bn, commit, date, host), g in order:
        m = {k: wmean(g, k) for k in MET}
        d_fps = d_ft = ""
        if first is None:
            first = m
        else:
            d_fps = "" if m["fps"] is None or first["fps"] is None else "%+.1f" % (m["fps"] - first["fps"])
            d_ft = "" if m["ft_ms"] is None or first["ft_ms"] is None else "%+.1f" % (m["ft_ms"] - first["ft_ms"])
        print("  %-6s %-10s %-10s %-6s %-7s %7d %6s %7s %6s %6s %6s %7s %7s" % (
            fmt(bn, "d"), (commit or "-")[:10], date or "-", host, disp_label(g), sum(r["n"] for r in g),
            fmt(m["fps"], ".1f"), fmt(m["ft_ms"], ".1f"), fmt(m["nd_ms"], ".1f"), fmt(m["lg_ms"], ".1f"), fmt(m["gb_ms"], ".1f"), d_fps, d_ft))


def cmd_where(a):
    f = flt_of(a)
    con = open_db()
    rows = disp_select(select_samples(con, f), f)
    con.close()
    desc = area_desc(f)
    if not rows:
        print("where %s: no samples" % desc)
        return 1
    print("where %s (chg windows %s)" % (desc, "included" if f.get("chg") else "excluded"))
    for s in speed_blocks(speed_arg(a, None), rows):
        rs = [r for r in rows if r["speed"] == s]
        print("speed %s, %s" % (s, speed_note(rs)))
        if rs:
            where_block(rs)
        else:
            print("  no samples at speed %s" % s)
    return 0


def spots_block(rs, top):
    spots = collections.OrderedDict()
    for r in rs:
        if r["x"] is None or r["z"] is None:
            continue
        key = (r["map"], r["entry"], int(round(r["x"] / SPOT_STEP)) * SPOT_STEP, int(round(r["z"] / SPOT_STEP)) * SPOT_STEP)
        spots.setdefault(key, []).append(r)
    if not spots:
        print("  no spots: no window with a position in the selection (imported history has none)")
        return False
    ranked = sorted(spots.items(), key=lambda kv: (-len({r["run_id"] for r in kv[1]}), -sum(r["n"] for r in kv[1])))[:top]
    print("  spots (end position rounded to %d units; %d spot(s) in all)" % (SPOT_STEP, len(spots)))
    print("  %-14s %5s %6s %6s %-7s %5s %8s %6s %7s" % ("map", "entry", "x", "z", "disp", "runs", "windows", "fps", "ft_ms"))
    for (mp, en, x, z), g in ranked:
        print("  %-14s %5s %6d %6d %-7s %5d %8d %6s %7s" % (mp, en, x, z, disp_label(g), len({r["run_id"] for r in g}), sum(r["n"] for r in g),
              fmt(wmean(g, "fps"), ".1f"), fmt(wmean(g, "ft_ms"), ".1f")))
    return True


def cmd_spots(a):
    f = flt_of(a)
    con = open_db()
    rows = disp_select(select_samples(con, f), f)
    con.close()
    if not rows:
        print("no spots: no window in the selection")
        return 1
    print("spots, area %s" % area_desc(f))
    ok = False
    for s in speed_blocks(speed_arg(a, None), rows):
        rs = [r for r in rows if r["speed"] == s]
        print("speed %s, %s" % (s, speed_note(rs)))
        ok = spots_block(rs, a.top) or ok
    return 0 if ok else 1


def pick_builds(runs, a, b):
    def sel(key):
        return [r for r in runs if key == str(r["build_no"]) or (r["commit"] or "").startswith(key) and len(key) >= 4]
    return sel(a), sel(b)


def cmd_compare(a):
    bd = bench_def(a.bench)
    if not bd:
        print("no bench named %s" % a.bench)
        return 4
    f = flt_of(a)
    runs = disp_select(filtered_runs(a.bench, f) if has_area(f) else bench_runs(a.bench, f), f)
    if a.last:
        seen = []
        for r in runs:
            if r["commit"] not in seen:
                seen.append(r["commit"])
        if len(seen) < 2:
            print("need two builds for %s, found %d" % (a.bench, len(seen)))
            return 1
        ka, kb = seen[-2], seen[-1]
    else:
        ka, kb = a.A, a.B
    A, B = pick_builds(runs, ka, kb)
    if not A or not B:
        print("no runs for %s or %s in %s (scene filter %s, area %s)" % (ka, kb, a.bench, bd.get("scene_match") or "none", f or "none"))
        return 1

    def mean_m(rs):
        keys = sorted({k for r in rs for k in r["m"]})
        return {k: sum(r["m"][k] for r in rs if k in r["m"]) / len([r for r in rs if k in r["m"]]) for k in keys}
    sa = sorted({r["speed"] for r in A})
    sb = sorted({r["speed"] for r in B})
    same = sa == sb
    print("compare %s: %s vs %s; delta = B - A; area %s; speed %s; disp %s" % (a.bench, ka, kb, f or "all", speed_arg(a, bd),
          disp_label(A + B) if A + B else "-"))
    if not same:
        print("WARNING: different speeds. %s runs: %s. %s runs: %s. No delta is printed." % (ka, ", ".join(sa), kb, ", ".join(sb)))
    for s in speed_blocks(speed_arg(a, bd), A + B):
        As = [r for r in A if r["speed"] == s]
        Bs = [r for r in B if r["speed"] == s]
        if not As and not Bs:
            print("speed %s: no runs of %s or %s" % (s, ka, kb))
            continue
        ma, mb = mean_m(As), mean_m(Bs)
        print("speed %s, %s: %d run(s) vs %d run(s)" % (s, speed_note(As + Bs), len(As), len(Bs)))
        print("  %-14s %10s %10s %10s %9s" % ("metric", ka[:10], kb[:10], "delta", "pct"))
        keys = [k for k in ORDER if k in ma or k in mb] + sorted(k for k in set(ma) | set(mb) if k not in ORDER)
        for k in keys:
            va, vb = ma.get(k), mb.get(k)
            if same and va is not None and vb is not None:
                pct = (vb - va) / va * 100 if va else float("nan")
                print("  %-14s %10.2f %10.2f %+10.2f %+8.1f%%" % (k, va, vb, vb - va, pct))
            else:
                print("  %-14s %10s %10s %10s %9s" % (k, fmt(va, ".2f"), fmt(vb, ".2f"), "-", "-"))
        if same and Bs:
            _, lines = gate_lines(bd, [r for r in runs if r["speed"] == s], mb)
            print("gates on %s:" % kb)
            for ln in lines or ["none"]:
                print("  " + ln)
    return 0


def cmd_trend(a):
    bd = bench_def(a.bench)
    if not bd:
        print("no bench named %s" % a.bench)
        return 4
    f = flt_of(a)
    runs = disp_select(filtered_runs(a.bench, f) if has_area(f) else bench_runs(a.bench, f), f)
    for s in speed_blocks(speed_arg(a, bd), runs):
        rs = [r for r in runs if r["speed"] == s]
        print("speed %s, %s" % (s, speed_note(rs)))
        if a.metric:
            print("trend %s %s (area %s)" % (a.bench, a.metric, f or "all"))
            prev = None
            for r in rs:
                if a.metric not in r["m"]:
                    continue
                v = r["m"][a.metric]
                d = "" if prev is None else "  d %+.2f" % (v - prev)
                print("  %s %-10s %-7s %10.2f%s" % (r["date"], r["commit"] or "-", r["disp"], v, d))
                prev = v
            continue
        scenes = []
        for r in rs:
            if r["scene"] not in scenes:
                scenes.append(r["scene"])
        for sc in scenes:
            print(sc)
            prev = None
            for r in [x for x in rs if x["scene"] == sc]:
                m = r["m"]
                fps, ft = m.get("fps", float("nan")), m.get("ft_ms", float("nan"))
                d = "" if prev is None else "  d fps %+.1f d ft %+.1f" % (fps - prev[0], ft - prev[1])
                print("  %s %-8s %-7s w%-2s fps %5s ft %5s nd %5s lg %5s gb %5s x %-10s z %-10s %s%s" % (
                    r["date"], r["commit"], r["disp"], int(m.get("windows", 0)), "%.1f" % fps, "%.1f" % ft, "%.1f" % m.get("nd_ms", float("nan")),
                    "%.1f" % m.get("lg_ms", float("nan")), "%.1f" % m.get("gb_ms", float("nan")), r["x_range"], r["z_range"], r["label"], d))
                prev = (fps, ft)
    return 0


def cmd_check(a):
    con = open_db()
    row = con.execute("SELECT * FROM run WHERE id = ?", (a.run_id,)).fetchone()
    if not row:
        inv = con.execute("SELECT bench, reason FROM run_invalid WHERE id = ?", (a.run_id,)).fetchone()
        print("run %d is marked invalid (%s): %s" % (a.run_id, inv[0], inv[1]) if inv else "no run %d" % a.run_id)
        return 4
    bd = bench_def(row["bench"]) or {}
    sp = row["speed"] or "unknown"
    runs = [r for r in bench_runs(row["bench"]) if r["speed"] == sp]
    vals = {k: v for k, v in con.execute("SELECT key, value FROM metric WHERE run_id = ? AND win = 'run'", (a.run_id,)).fetchall()}
    con.close()
    ok, lines = gate_lines(bd, runs, vals)
    print("run %d %s (%s) speed %s" % (a.run_id, row["bench"], row["scene"] or "-", sp))
    for ln in lines or ["no gates"]:
        print("  " + ln)
    print("result: %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


def cmd_correct(a):
    """Appends a correction record (no run_id, kind correction) for run a.run_id: the run stays in runs.jsonl and is marked invalid in the DB."""
    with runs_lock():
        if a.run_id not in {r["run_id"] for r in read_runs()}:
            print("no run %d in runs.jsonl. Nothing was appended." % a.run_id)
            return 4
        rec = {"bench": "note", "kind": "correction", "date": today(), "ts": now_iso(), "row": a.row, "refers_run_id": a.run_id,
               "invalid": True, "reason": a.why}
        with RUNS.open("a", encoding="utf-8", newline="\n") as f:
            f.write(json.dumps(rec, separators=(",", ":")) + "\n")
        rebuild_db()
    print("correction for run %d appended; run %d is invalid in the queries" % (a.run_id, a.run_id))
    return 0


def cmd_rebuild(a):
    with runs_lock():
        nb, nr, nm, ns = rebuild_db()
    for line, file_id, derived, bench in DUP_LOG:
        print("warning: runs.jsonl line %d has run_id %d, already used by an earlier record: indexed as run %d (bench %s)" % (line, file_id, derived, bench))
    print("rebuilt %s: %d bench(es), %d run(s), %d metric row(s), %d sample row(s)" % (DB.relative_to(REPO), nb, nr, nm, ns))
    return 0


def cmd_selftest_gst(a):
    """DO0: gst_cmp on temporary files: equal gives PASS, one changed hash gives DIFF at its draw."""
    import tempfile
    base = "d 0 h 00000001\nd 1 h 00000002\nd 2 h 00000003\n"
    changed = base.replace("d 1 h 00000002", "d 1 h 00000009")
    with tempfile.TemporaryDirectory() as td:
        pa, pb, pc = Path(td) / "a.txt", Path(td) / "b.txt", Path(td) / "c.txt"
        pa.write_text(base, encoding="utf-8"); pb.write_text(base, encoding="utf-8"); pc.write_text(changed, encoding="utf-8")
        fe, _ = gst_cmp(pa, pb)
        fd, lines = gst_cmp(pa, pc)
    ok = fe == 0 and fd == 1 and "gst draw 1 DIFF" in lines[0]
    print("selftest-gst %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


def main(argv):
    p = argparse.ArgumentParser(description="named benches, run log, sample index and area queries")
    sub = p.add_subparsers(dest="cmd", required=True)
    x = sub.add_parser("list"); x.add_argument("--tag"); x.set_defaults(f=cmd_list)
    x = sub.add_parser("show"); x.add_argument("bench"); x.set_defaults(f=cmd_show)
    x = sub.add_parser("run"); x.add_argument("bench"); x.add_argument("--row", required=True)
    x.add_argument("--why", default=""); x.add_argument("--label", default=""); x.add_argument("--build", type=int); x.add_argument("--commit")
    x.add_argument("--speed", choices=("turbo", "normal")); x.add_argument("--lane", default="", help="test lane build (build3ds/lane-<lane>/pm_3ds.3dsx)")
    x.set_defaults(f=cmd_run)
    x = sub.add_parser("ingest"); x.add_argument("log"); x.add_argument("--bench", required=True); x.add_argument("--host", required=True)
    x.add_argument("--build", type=int); x.add_argument("--commit"); x.add_argument("--row", default="manual"); x.add_argument("--label", default="")
    x.add_argument("--note", default=""); x.add_argument("--device", default=""); x.add_argument("--speed", choices=SPEEDS)
    x.set_defaults(f=cmd_ingest)
    x = sub.add_parser("ingest-last"); x.add_argument("--log", required=True); x.add_argument("--scenario", required=True)
    x.add_argument("--row", default="azt"); x.add_argument("--rc", type=int, required=True); x.add_argument("--label", default="")
    x.add_argument("--build", type=int); x.add_argument("--commit"); x.add_argument("--shots", default="")
    x.add_argument("--speed", choices=SPEEDS, default="unknown"); x.add_argument("--frame-limit", type=float)
    x.add_argument("--warm", type=int, choices=[0, 1])  # AZT2: 1 warm restart in a kept Azahar, 0 cold; absent when unknown
    x.add_argument("--wall-s", type=float); x.add_argument("--until-s", type=float); x.add_argument("--end-after-until-s", type=float)  # AZT10b-2: run timing
    x.add_argument("--wait-s", type=float); x.add_argument("--boot-s", type=float)  # AZT12: queue wait (enqueue to grant), boot (Azahar start to the first game line)
    x.set_defaults(f=cmd_ingest_last)
    x = sub.add_parser("build-at"); x.add_argument("commit"); x.add_argument("bench"); x.add_argument("--row", required=True)
    x.add_argument("--why", default=""); x.add_argument("--label", default=""); x.add_argument("--dry-run", action="store_true")
    x.set_defaults(f=cmd_build_at)
    x = sub.add_parser("base"); x.add_argument("bench", nargs="?"); x.add_argument("--fill", action="store_true")
    x.add_argument("--drop", action="store_true", help="remove the stored shots of bench at --commit (or the merge-base)")
    x.add_argument("--prebuild", action="store_true", help="BASEBIN: put the base build of the merge-base (or --commit) into the basebin store")
    x.add_argument("--check", action="store_true", help="cachecheck: stale basebin entries (with --cold: one cold rebuild; --shots: one shot rerun)")
    x.add_argument("--cold", action="store_true", help="base --check: rebuild the entry of --commit (else a random one) cold, compare the 3dsx bytes")
    x.add_argument("--shots", action="store_true", help="base --check: run one random stored bench again, compare the shots")
    x.add_argument("--adopt", metavar="ROW"); x.add_argument("--parent")  # BASEREUSE
    x.add_argument("--commit"); x.add_argument("--row", default=None); x.set_defaults(f=cmd_base)
    x = sub.add_parser("cmp"); x.add_argument("bench"); x.add_argument("--row", required=True); x.add_argument("--commit"); x.add_argument("--expect", help="MCOPY1: a DIFF of drec.txt passes when the log has `WORD f<m>` with m at or before its frame")
    x.set_defaults(f=cmd_cmp)
    x = sub.add_parser("selftest-expect"); x.set_defaults(f=cmd_selftest_expect)
    x = sub.add_parser("selftest-gst"); x.set_defaults(f=cmd_selftest_gst)
    x = sub.add_parser("selftest-key"); x.set_defaults(f=cmd_selftest_key)
    x = sub.add_parser("import-csv"); x.set_defaults(f=cmd_import_csv)
    x = sub.add_parser("where"); add_area(x); x.set_defaults(f=cmd_where)
    x = sub.add_parser("spots"); add_area(x); x.add_argument("--top", type=int, default=20); x.set_defaults(f=cmd_spots)
    x = sub.add_parser("compare"); x.add_argument("bench"); x.add_argument("A", nargs="?"); x.add_argument("B", nargs="?")
    x.add_argument("--last", type=int); add_area(x); x.set_defaults(f=cmd_compare)
    x = sub.add_parser("trend"); x.add_argument("bench"); x.add_argument("metric", nargs="?"); add_area(x); x.set_defaults(f=cmd_trend)
    x = sub.add_parser("check"); x.add_argument("run_id", type=int); x.set_defaults(f=cmd_check)
    x = sub.add_parser("slow"); x.add_argument("--min", type=float, default=8.0, help="list scenarios with a median until_s above this (AZT11-5)"); x.set_defaults(f=cmd_slow)
    x = sub.add_parser("azstat"); x.add_argument("--since", default="", help="ISO date or time (default today)"); x.add_argument("--row", default="", help="one row (its runs and the pool.log lines of build3ds/wt/<row>)"); x.set_defaults(f=cmd_azstat)
    x = sub.add_parser("rebuild"); x.set_defaults(f=cmd_rebuild)
    x = sub.add_parser("tour-report"); x.add_argument("run_id", type=int); x.set_defaults(f=cmd_tour_report)
    x = sub.add_parser("tour-curate"); x.add_argument("run_id", type=int, nargs="?", default=None); x.add_argument("--slow-ms", type=float, default=33.3)
    x.add_argument("--top", type=int, default=20); x.add_argument("--per-area", type=int, default=1)
    x.add_argument("--dry-run", action="store_true", help="print the list, write nothing"); x.set_defaults(f=cmd_tour_curate)
    x = sub.add_parser("correct"); x.add_argument("run_id", type=int); x.add_argument("--why", required=True); x.add_argument("--row", default="BENCHFIX")
    x.set_defaults(f=cmd_correct)
    a = p.parse_args(argv)
    if a.cmd == "compare" and not a.last and not (a.A and a.B):
        p.error("compare needs <buildA> <buildB> or --last 2")
    if a.cmd == "compare" and a.last:
        a.last = True
    return a.f(a)


if __name__ == "__main__":
    sys.stdout.reconfigure(line_buffering=True)  # AZHANG: a redirected run writes each line at once
    sys.exit(main(sys.argv[1:]))
