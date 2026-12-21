#!/usr/bin/env python3
"""consoleq.py: one azt scenario as a ctr-devkit queue run (CONSOLEQ1). Stdlib only. Never touches the console itself
except `run` without --dry-run, which the orchestrator calls.

  consoleq.py manifest [--scenario NAME] [--out PATH]
      Writes the queue manifest (devupdate queue JSON) for one scenario of 3ds/tools/azt_scenarios.json (read only).
      switches = the scenario's "debug" field (the same string bench.py passes with -d), until = its "until",
      timeout_s = its "cap" + BOOT_S (the entry timeout counts from process start, boot included), collect = [] (the kit's
      collect reads only the queue folder, so latest.log never arrives: the log is fetched with files get, see run).
      No padfile, no shots field (the debug string has them).
  consoleq.py run IP [--scenario NAME] [--manifest PATH] [--dry-run]
      Steps: devlink queue add, devlink queue start. Prints each exact command first.
      --dry-run: prints the manifest and the commands, runs nothing.
      Then the orchestrator polls `queue status` until state=done, waits BOOT_S/4 s (the relaunch after the last entry
      rotates log.txt to log.old), and runs the two commands printed at the end: queue pull, then files get @/previous.log.
  consoleq.py parse LOG [--scenario NAME]
      One result line from a collected latest.log: until seen, the last logstat frame time (work and wall ms per frame),
      the last PG0 flush line (calls N). Exit 0 only when the until line and a logstat line are both found.

Frame time: the logstat line of pm_log_stat (pm_log.c). The PG0 flush line (pm_gpu.c) has no frame time, so the
flush count comes from PG0 and the frame time from logstat. Format facts: pm_log.c "logstat frames %u work %.2f ms wall %.2f ms",
pm_gpu.c "PG0 flush per frame %u.%02u (empty %u.%02u), rects %u consecutive %u, calls %u, causes:".
"""
import argparse, json, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
SCEN = os.path.join(ROOT, "3ds", "tools", "azt_scenarios.json")
DEVLINK = os.path.join(ROOT, "3ds", "tools", "devlink.py")
DEFAULT_SCEN = "mim01_ring_det"
PARSE_SWITCHES = ("logstat", "phase")  # PMDL("logstat") in pm_main.c; pm_ph_cen (gp_on) from ph_want = debug "phase" in pm_phase.c
BOOT_S = 60  # GUESS: seconds for the title to boot before the entry starts its until count (the entry timeout counts from process start)
LOGSTAT_RE = re.compile(r"logstat frames (\d+) work ([\d.]+) ms wall ([\d.]+) ms")
PG0_RE = re.compile(r"PG0 flush per frame [\d.]+ \(empty [\d.]+\), rects \d+ consecutive \d+, calls (\d+),")


def scenario(name):
    with open(SCEN, encoding="utf-8") as f:
        doc = json.load(f)
    for s in doc["scenarios"]:
        if s.get("name") == name:
            return s
    raise SystemExit("consoleq: no scenario %r in azt_scenarios.json" % name)


def build_manifest(name):
    s = scenario(name)
    until = str(s.get("until", ""))
    if not until:
        raise SystemExit("consoleq: scenario %s has no until" % name)
    if any(ch in until for ch in "(){}"):
        raise SystemExit("consoleq: scenario %s until has groups or counts (the console matcher is small)" % name)
    re.compile(until)
    switches = str(s.get("debug", "")).strip()
    for word in PARSE_SWITCHES:  # the logstat line (pm_log_stat) and the PG0 flush line (phase mode, pm_gpu_gbiprof_report) need these
        if word not in switches.split():
            switches = (switches + " " + word).strip()
    entry = {"name": name, "switches": switches, "until": until, "frames": 0,
             "timeout_s": int(s.get("cap") or 30) + BOOT_S, "collect": []}
    if "\t" in entry["switches"] or "\n" in entry["switches"]:
        raise SystemExit("consoleq: scenario %s debug has a tab or newline" % name)
    return {"defaults": {}, "entries": [entry]}


def cmd_manifest(a):
    doc = build_manifest(a.scenario)
    out = a.out or os.path.join(ROOT, "build3ds", "out", "consoleq", a.scenario + ".json")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8") as f:
        json.dump(doc, f, indent=1)
        f.write("\n")
    print(out)
    return 0


def cmd_run(a):
    doc = build_manifest(a.scenario)
    man = a.manifest or os.path.join(ROOT, "build3ds", "out", "consoleq", a.scenario + ".json")
    if a.dry_run:
        print(json.dumps(doc, indent=1))
    else:
        os.makedirs(os.path.dirname(man), exist_ok=True)
        with open(man, "w", encoding="utf-8") as f:
            json.dump(doc, f, indent=1)
            f.write("\n")
    base = [sys.executable, DEVLINK, a.ip]
    steps = [base + ["queue", "add", man], base + ["queue", "start"]]
    for c in steps:
        print("consoleq: " + " ".join(c), flush=True)
    if not a.dry_run:
        for c in steps:
            rc = subprocess.call(c)
            if rc != 0:
                print("consoleq: step failed rc %d: %s" % (rc, " ".join(c)))
                return rc
    dest = os.path.join(ROOT, "build3ds", "out", "consoleq", "pull_" + a.scenario)
    print("consoleq: after queue status state=done, pull: " + " ".join(base + ["queue", "pull", dest]), flush=True)
    print("consoleq: then wait %d s, then the entry log (the boot after the entry moved it to previous.log): %s"
          % (BOOT_S // 4, " ".join(base + ["files", "get", "@/previous.log", "-o", os.path.join(dest, "previous.log")])), flush=True)
    return 0


def cmd_parse(a):
    until = str(scenario(a.scenario).get("until", ""))
    with open(a.log, encoding="utf-8", errors="replace") as f:
        text = f.read()
    seen = re.search(until, text, re.M) is not None
    stat = LOGSTAT_RE.findall(text)
    pg0 = PG0_RE.findall(text)
    if stat:
        frames, work, wall = stat[-1]
    else:
        frames, work, wall = "NA", "NA", "NA"
    calls = pg0[-1] if pg0 else "NA"
    ok = seen and bool(stat)
    print("consoleq name=%s until=%d frames=%s work_ms=%s wall_ms=%s flush_calls=%s result=%s"
          % (a.scenario, int(seen), frames, work, wall, calls, "ok" if ok else "FAIL"))
    return 0 if ok else 1


def main(argv):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    m = sub.add_parser("manifest")
    m.add_argument("--scenario", default=DEFAULT_SCEN)
    m.add_argument("--out")
    m.set_defaults(fn=cmd_manifest)
    r = sub.add_parser("run")
    r.add_argument("ip")
    r.add_argument("--scenario", default=DEFAULT_SCEN)
    r.add_argument("--manifest")
    r.add_argument("--dry-run", action="store_true")
    r.set_defaults(fn=cmd_run)
    q = sub.add_parser("parse")
    q.add_argument("log")
    q.add_argument("--scenario", default=DEFAULT_SCEN)
    q.set_defaults(fn=cmd_parse)
    a = p.parse_args(argv)
    return a.fn(a)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
