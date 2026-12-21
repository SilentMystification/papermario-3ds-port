#!/usr/bin/env python3
# mergeq.py: the merge queue (PIPE2). Merges the rows in order with merge_row.sh and writes build3ds/out/status.json
# after every step and every 20 s (heartbeat). It does not wait for the post-merge audit: only merge_row's own refusal
# (exit 8, postmerge_FAIL.txt) stops it. On a conflict it runs `git merge main` in the row worktree and stops with a reason
# when the conflict is only in files the row did not change (conflict_outside_row), only in a kit gitlink (kit_conflict),
# or in row files (conflict_in_row_files). It never resolves code.
#
# Run in the main folder (the root is the current folder):
#   python3 3ds/tools/mergeq.py [--rows FILE] [--out DIR] [--build-push] [ROW ...]
#   python3 3ds/tools/mergeq.py --check [STATUS.json]      prints OK or FAULT (mergeq_check.sh); exit 0 OK, 1 FAULT
# Rows come from argv and from FILE (one row per line; # starts a comment). Exit: 0 all merged, 2 usage, 3 stopped.
# --build-push runs build3ds/out/build_push.sh after the last row (it pushes to the console: only on the user's word).
# Test seams (environment): MERGE_ROW = merge_row script (default 3ds/tools/merge_row.sh), MERGEQ_GIT = git program.
import argparse, json, os, subprocess, sys, threading, time

HEARTBEAT_S = 20
STALE_S = 120
MERGE_ROW_TIMEOUT_S = 900
BUILD_PUSH_TIMEOUT_S = 3000
DEFAULT_STATUS = "build3ds/out/status.json"
MAIN_MERGE_REASON = {"row": "conflict_in_row_files", "outside": "conflict_outside_row",
                     "kit": "kit_conflict", "error": "main_merge_error"}


class Queue:
    def __init__(self, out, rows):
        self.out = out
        self.rows = list(rows)
        self.done = []
        self.lock = threading.Lock()
        self.path = os.path.join(out, "status.json")
        self.st = {"state": "running", "row": "", "step": "start", "last_result": "", "heartbeat_unix": 0,
                   "pid": os.getpid(), "rows_left": len(self.rows)}

    def put(self, **kw):
        # every status write: the fields given, the heartbeat time, the rows not yet merged
        with self.lock:
            self.st.update(kw)
            self.st["heartbeat_unix"] = time.time()
            self.st["rows_left"] = len([r for r in self.rows if r not in self.done])
            tmp = self.path + ".tmp"
            with open(tmp, "w") as f:
                json.dump(self.st, f, indent=1)
            os.replace(tmp, self.path)


def last_line(text):
    lines = [x for x in text.strip().splitlines() if x.strip()]
    return lines[-1][:300] if lines else ""


def run_cmd(args, cwd=None, timeout=None):
    p = subprocess.run(args, cwd=cwd, capture_output=True, text=True, timeout=timeout)
    return p.returncode, p.stdout + p.stderr


def git(args, cwd):
    prog = os.environ.get("MERGEQ_GIT", "git")
    return subprocess.run([prog] + args, cwd=cwd, capture_output=True, text=True)


def run_merge_row(row):
    script = os.environ.get("MERGE_ROW", "3ds/tools/merge_row.sh")
    return run_cmd(["sh", script, row], timeout=MERGE_ROW_TIMEOUT_S)


def main_merge(wt):
    # `git merge main` in the row worktree. Returns (kind, paths): clean, row, outside, kit, error.
    p = git(["merge", "--no-edit", "main"], wt)
    if p.returncode == 0:
        return "clean", []
    ls = git(["ls-files", "-u"], wt).stdout
    unm = []
    for line in ls.splitlines():
        if "\t" not in line:
            continue
        meta, path = line.split("\t", 1)
        unm.append((meta.split()[0], path))
    git(["merge", "--abort"], wt)
    if not unm:
        return "error", []
    paths = sorted(set(p2 for _, p2 in unm))
    if all(mode == "160000" for mode, _ in unm):
        return "kit", paths
    changed = set(git(["diff", "--name-only", "main...HEAD"], wt).stdout.split())
    if all(x not in changed for x in paths):
        return "outside", paths
    return "row", paths


def conflict(q, row):
    # merge_row reported conflicts (exit 3). Returns None when resolved (main merged clean, merge_row retried), else a reason.
    wt = os.path.join("build3ds", "wt", row)
    if not os.path.isdir(wt):
        return "no_worktree: " + wt
    q.put(step="main merge " + row, last_result="git merge main in " + wt)
    kind, paths = main_merge(wt)
    q.put(last_result="main merge %s: %s" % (kind, " ".join(paths)))
    if kind == "clean":
        q.put(step="merge_row retry " + row)
        rc, out = run_merge_row(row)
        q.put(last_result="retry rc %d: %s" % (rc, last_line(out)))
        return None if rc == 0 else "merge_rc_%d_after_main" % rc
    if kind not in MAIN_MERGE_REASON:
        return "main_merge_error"
    return "%s: %s" % (MAIN_MERGE_REASON[kind], " ".join(paths))


def merge_one(q, row):
    # returns None when the row merged, else the stop reason
    q.put(row=row, step="merge_row " + row)
    rc, out = run_merge_row(row)
    q.put(last_result="merge_row rc %d: %s" % (rc, last_line(out)))
    if rc == 0:
        return None
    if rc == 3:
        return conflict(q, row)
    if rc == 8:
        return "postmerge_fail: " + last_line(out)
    if rc == 7:
        return "not_queued"
    if rc == 10:
        return "kit_gitlink"
    return "merge_rc_%d" % rc


def heartbeat(q, stop):
    while not stop.wait(HEARTBEAT_S):
        q.put()


def run_queue(q, build_push):
    stop = threading.Event()
    threading.Thread(target=heartbeat, args=(q, stop), daemon=True).start()
    reason = None
    try:
        q.put(step="start")
        for row in q.rows:
            reason = merge_one(q, row)
            if reason:
                break
            q.done.append(row)
            q.put(row=row, step="merged " + row, last_result="MERGED " + row)
        if reason is None and build_push:
            q.put(row="", step="build_push")
            for f in ("push_latest.txt", "build_ready.txt"):
                try:
                    os.remove(os.path.join("build3ds", "out", f))
                except OSError:
                    pass
            rc, out = run_cmd(["sh", "build3ds/out/build_push.sh"], timeout=BUILD_PUSH_TIMEOUT_S)
            if rc != 0:
                reason = "build_push_rc_%d" % rc
            q.put(last_result="build_push rc %d" % rc)
    finally:
        stop.set()
    if reason is None:
        q.put(state="done", row="", step="done", last_result="all rows merged")
        return 0
    q.put(state="stopped", step="stop", last_result="STOP " + reason)
    return 3


def pid_alive(pid):
    if os.name == "nt":
        p = subprocess.run(["tasklist", "/FI", "PID eq %d" % pid, "/NH"], capture_output=True, text=True)
        return str(pid) in p.stdout
    try:
        os.kill(pid, 0)
    except PermissionError:
        return True
    except OSError:
        return False
    try:  # a zombie (killed, not yet reaped) is dead
        with open("/proc/%d/stat" % pid) as f:
            return f.read().rsplit(")", 1)[1].split()[0] != "Z"
    except OSError:
        return True


def check(path):
    # returns (exit code, line): OK for a running queue with a live pid and a fresh heartbeat, or a done queue
    try:
        with open(path) as f:
            s = json.load(f)
    except (OSError, ValueError) as e:
        return 1, "FAULT no readable status %s: %s" % (path, e)
    st = s.get("state")
    where = "row %s step %s" % (s.get("row", ""), s.get("step", ""))
    if st == "running":
        if not pid_alive(int(s.get("pid", 0))):
            return 1, "FAULT pid %s dead while running: %s" % (s.get("pid"), where)
        age = time.time() - float(s.get("heartbeat_unix", 0))
        if age > STALE_S:
            return 1, "FAULT heartbeat %d s old while running: %s" % (age, where)
        return 0, "OK running: %s rows_left %s" % (where, s.get("rows_left"))
    if st == "done":
        return 0, "OK done: rows_left %s" % s.get("rows_left")
    if st == "stopped":
        return 1, "FAULT stopped: %s: %s" % (where, s.get("last_result", ""))
    return 1, "FAULT unknown state %r" % (st,)


def read_rows(args):
    rows = list(args.rows_argv)
    if args.rows:
        with open(args.rows) as f:
            for line in f:
                line = line.split("#", 1)[0].strip()
                if line:
                    rows.append(line)
    return rows


def main(argv):
    ap = argparse.ArgumentParser(description="merge queue (PIPE2)")
    ap.add_argument("rows_argv", nargs="*", metavar="ROW")
    ap.add_argument("--rows", metavar="FILE")
    ap.add_argument("--out", metavar="DIR")
    ap.add_argument("--build-push", action="store_true")
    ap.add_argument("--check", nargs="?", const=DEFAULT_STATUS, metavar="STATUS")
    args = ap.parse_args(argv)
    if args.check is not None:
        rc, line = check(args.check)
        print(line)
        return rc
    rows = read_rows(args)
    if not rows:
        print("usage: mergeq.py [--rows FILE] [--out DIR] [--build-push] [ROW ...]", file=sys.stderr)
        return 2
    out = args.out or os.path.join("build3ds", "out")
    os.makedirs(out, exist_ok=True)
    q = Queue(out, rows)
    q.put()
    return run_queue(q, args.build_push)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
