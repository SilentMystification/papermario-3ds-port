#!/usr/bin/env python3
# pipe_budget.py: the timing budgets of the build pipeline (PIPEGUARD, PIPE2 section).
# Every gate stage writes its seconds with `record`; `check` compares the last record of each stage with the budget in
# 3ds/logs/pipe_budget.csv and prints one line OVER <stage> <seconds> <budget> per stage over its budget.
#
#   python3 3ds/tools/pipe_budget.py check [TIMES.jsonl]      exit 0 within budget, 1 OVER (default build3ds/out/pipe_times.jsonl)
#   python3 3ds/tools/pipe_budget.py record STAGE SECONDS [--file F] [--waited S]
#                                                             appends one line: stage, seconds, commit, load, cores, cores_waited
#   python3 3ds/tools/pipe_budget.py --status                 prints the one health line, exit 0
# Environment: PM_CORE_WAIT = seconds the stage waited for a core (default 0, same as --waited). PM_PIPE_BUDGET and
# PM_PIPE_TIMES replace the csv and the times file (the host test uses them).
# A missing times file or a stage without a budget is no finding. Budgets rise only in a commit that edits the csv.
import csv, json, os, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
BUDGET_CSV = os.environ.get("PM_PIPE_BUDGET") or os.path.join(ROOT, "3ds", "logs", "pipe_budget.csv")
TIMES = os.environ.get("PM_PIPE_TIMES") or os.path.join(ROOT, "build3ds", "out", "pipe_times.jsonl")
QUEUE_DIR = os.path.join(ROOT, "build3ds", "out", "postmerge_q")
FAIL_FILE = os.path.join(ROOT, "build3ds", "out", "postmerge_FAIL.txt")
GATE_STAGE = "fast_gate_total"


def load_budgets(path=BUDGET_CSV):
    out = {}
    if not os.path.isfile(path):
        return out
    with open(path, newline="") as f:
        rows = [r for r in csv.reader(f) if r and not r[0].startswith("#")]
    for r in rows[1:]:  # first row is the header: stage,budget_s,reason
        if len(r) >= 2 and r[1].strip():
            out[r[0].strip()] = float(r[1])
    return out


def load_times(path):
    """Last record of each stage. Lines that are not JSON objects are skipped."""
    last = {}
    if not os.path.isfile(path):
        return last
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            try:
                rec = json.loads(line)
            except ValueError:
                continue
            if isinstance(rec, dict) and "stage" in rec and "seconds" in rec:
                last[rec["stage"]] = rec
    return last


def check(times_path, budgets):
    last = load_times(times_path)
    over = 0
    for stage in sorted(budgets):
        rec = last.get(stage)
        if rec is None:
            continue
        secs = float(rec["seconds"])
        if secs > budgets[stage]:
            over += 1
            print("OVER %s %g %g" % (stage, secs, budgets[stage]))
    if over == 0:
        print("pipe_budget OK: %d stages checked" % len([s for s in budgets if s in last]))
        return 0
    return 1


def git_commit():
    try:
        r = subprocess.run(["git", "-C", ROOT, "rev-parse", "--short", "HEAD"], capture_output=True, text=True, timeout=10)
        if r.returncode == 0 and r.stdout.strip():
            return r.stdout.strip()
    except (OSError, subprocess.SubprocessError):
        pass
    return "none"


def record(stage, seconds, path, waited):
    try:
        l1, l5, l15 = os.getloadavg()
    except OSError:
        l1 = l5 = l15 = -1.0
    rec = {"t": int(time.time()), "stage": stage, "seconds": float(seconds), "commit": git_commit(),
           "load1": round(l1, 2), "load5": round(l5, 2), "load15": round(l15, 2),
           "cores": os.cpu_count() or 1, "cores_waited": float(waited)}
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "a") as f:
        f.write(json.dumps(rec, sort_keys=True) + "\n")
    return rec


def mergeq_line():
    script = os.path.join(ROOT, "3ds", "tools", "mergeq_check.sh")
    try:
        r = subprocess.run(["sh", script], cwd=ROOT, capture_output=True, text=True, timeout=30)
    except (OSError, subprocess.SubprocessError) as e:
        return "FAULT (%s)" % e.__class__.__name__
    first = (r.stdout.strip().splitlines() or [""])[0]
    return first or "none"


def status(times_path):
    last = load_times(times_path)
    gate = last.get(GATE_STAGE)
    gate_s = ("%gs" % float(gate["seconds"])) if gate else "none"
    try:
        l1 = os.getloadavg()[0]
    except OSError:
        l1 = -1.0
    queue = len([n for n in os.listdir(QUEUE_DIR) if n.endswith(".job")]) if os.path.isdir(QUEUE_DIR) else 0
    fail = "yes" if os.path.isfile(FAIL_FILE) else "no"
    print("pipe gate=%s load=%.2f/%d queue=%d fail=%s mergeq=%s" % (gate_s, l1, os.cpu_count() or 1, queue, fail, mergeq_line()))
    return 0


def usage():
    print("usage: pipe_budget.py check [TIMES] | record STAGE SECONDS [--file F] [--waited S] | --status", file=sys.stderr)
    return 2


def main(argv):
    if not argv:
        return usage()
    cmd = argv[0]
    if cmd == "--status":
        return status(TIMES)
    if cmd == "check":
        times = argv[1] if len(argv) > 1 else TIMES
        return check(times, load_budgets())
    if cmd == "record":
        if len(argv) < 3:
            return usage()
        path, waited = TIMES, os.environ.get("PM_CORE_WAIT", "0")
        rest = argv[3:]
        while rest:
            if rest[0] == "--file" and len(rest) > 1:
                path, rest = rest[1], rest[2:]
            elif rest[0] == "--waited" and len(rest) > 1:
                waited, rest = rest[1], rest[2:]
            else:
                return usage()
        try:
            float(argv[2])
        except ValueError:
            return usage()
        rec = record(argv[1], argv[2], path, waited)
        print("recorded %s %gs" % (rec["stage"], rec["seconds"]))
        return 0
    return usage()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
