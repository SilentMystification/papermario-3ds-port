#!/usr/bin/env python3
"""HOSTSPEED: runs the host.d units of nd_host_test.sh in a token-aware pool (replaces the 12-unit batch barrier).

Usage: host_sched.py <run list> <token list> <out dir> [<needs list>]
  run list:   one unit path per line (3ds/tests/host.d/<unit>.sh), started in this order when free.
  token list: "<unit path>:<token>" lines (/tmp or build3ds/out paths the unit names, grep -o of nd_host_test.sh).
  out dir:    per unit n (path with / changed to _): n.log (output), n.rc (exit code), n.s (seconds).
  needs list: optional "<unit path>\t<needed unit path>" lines (the HOSTSEL needs header of nd_host_test.sh). A unit starts
              only after every needed unit of the run list has finished (PIPE10: the time order alone started a reader before its producer).
A unit starts when fewer than PM_HOST_JOBS units run (default 8) and no running unit holds one of its tokens, so two units
that name one /tmp path never overlap (the rule the old batches kept). The unit runs by hostd_unit.sh.
Exit 0 once every unit has finished; the unit exit codes are in the .rc files (nd_host_test.sh reads them).
"""
import collections, os, queue, subprocess, sys, threading, time

run_file, tok_file, out = sys.argv[1], sys.argv[2], sys.argv[3]
jobs = int(os.environ.get("PM_HOST_JOBS", "8"))

units = [l.strip() for l in open(run_file) if l.strip()]
toks = collections.defaultdict(set)
for line in open(tok_file):
    f, _, k = line.rstrip("\n").partition(":")
    if f and k:
        toks[f].add(k)


UNIT_RUNNER = os.environ.get("PM_HOSTD_UNIT", "/work/3ds/tools/hostd_unit.sh")


def cmd_of(unit, n):
    # The unit runs by 3ds/tools/hostd_unit.sh (LD_PRELOAD literal, rc and s always written, timeout rc 124).
    return 'sh "%s" run "%s" "%s" "%s"' % (UNIT_RUNNER, unit, out, n)


done_q = queue.Queue()


def work(unit, n):
    s = time.time()
    rc = subprocess.call(["sh", "-c", cmd_of(unit, n)])
    rcf = os.path.join(out, n + ".rc")
    if not os.path.exists(rcf):  # the runner failed before its own rc: the scheduler writes the exit code
        with open(rcf, "w") as f:
            f.write("%d\n" % rc)
    # PRELOAD (PIPE2 rule 4): a trace with a preload error is invalid, so the unit fails (its read list is not stored)
    try:
        if "cannot be preloaded" in open(os.path.join(out, n + ".log"), errors="replace").read():
            with open(rcf, "w") as f:
                f.write("1\n")
            with open(os.path.join(out, n + ".log"), "a") as f:
                f.write("host_sched: FAIL trace invalid (cannot be preloaded): the unit fails\n")
    except OSError:
        pass
    sf = os.path.join(out, n + ".s")
    if not os.path.exists(sf):
        with open(sf, "w") as f:
            f.write("%d\n" % int(time.time() - s))
    done_q.put(unit)


# TIMES (PIPE2): longest unit first. The times file (host unit seconds of the last full run, /hso/times.txt) orders the start;
# a unit with no time goes first (unknown is treated as long).
tms = {}
try:
    for line in open(os.environ.get("PM_HOST_TIMES", "/hso/times.txt")):
        f = line.split()
        if len(f) == 2:
            tms[f[0]] = float(f[1])
except OSError:
    pass
units.sort(key=lambda u: -tms.get(u, 1e9))
pending = list(units)
running = {}  # unit -> its tokens
# PIPE10: a unit that reads a file of another unit (HOSTSEL needs) starts only after that unit of the run list has finished.
needs = collections.defaultdict(set)
if len(sys.argv) > 4:
    for line in open(sys.argv[4]):
        u, _, nd = line.rstrip("\n").partition("\t")
        if u and nd and nd != u:
            needs[u].add(nd)
inrun = set(units)
finished = set()
t0 = time.time()
while pending or running:
    locked = set()
    for r in running.values():
        locked |= r
    i = 0
    while i < len(pending) and len(running) < jobs:
        u = pending[i]
        tk = toks.get(u, set())
        if tk & locked or any(d in inrun and d not in finished for d in needs.get(u, ())):
            i += 1
            continue
        pending.pop(i)
        running[u] = tk
        locked |= tk
        threading.Thread(target=work, args=(u, u.replace("/", "_")), daemon=True).start()
    if not running and pending:
        print("host_sched: FAIL nothing can start (a needs cycle): %s" % ", ".join(pending), file=sys.stderr)
        sys.exit(2)
    if running:
        u = done_q.get()
        running.pop(u, None)
        finished.add(u)
print("host_sched: %d units, %d jobs, %.0f s" % (len(units), jobs, time.time() - t0), file=sys.stderr)
