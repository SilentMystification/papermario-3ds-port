#!/usr/bin/env python3
# pipe_layers.py: the map of the build pipeline (PIPEGUARD, PIPE2 section). The tracked list 3ds/logs/pipe_layers.txt has one
# line per component:  NAME | kind | owner | purpose | test
#   kind: layer, cache, audit, pool or script. owner: the row id that added it. test: a file under the repo that proves it,
#   or NOTEST. A cache line needs a test file that contains "cachecheck" (case-insensitive).
#
#   python3 3ds/tools/pipe_layers.py check [--root DIR] [--list FILE]
# Components are found in the code: the named layers (NAMES below) that appear in 3ds/tools or 3ds/tests, and the scripts
# that build.sh, merge_row.sh and post_merge.sh call from 3ds/tools. Exit 1 (FAIL) when a component has no line, a line
# names a test file that does not exist, a line has a bad field, a cache has no cachecheck, or a called script is missing.
# A line with NOTEST is a WARN only: the count is printed.
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
NAMES = ["HOSTSEL", "BASEREUSE", "POSTASYNC", "CPUPOOL", "DISKGC", "MAINBIN", "WTSYNC", "PCLOAD", "ROOTOWN",
         "TOOLDET", "PIPETEST", "KITGUARD", "MERGEQ", "CPUPRIO"]
CALLERS = ["3ds/build.sh", "3ds/tools/merge_row.sh", "3ds/tools/post_merge.sh"]
KINDS = {"layer", "cache", "audit", "pool", "script"}
SELF_FILES = {"pipe_layers.py", "pipe_layers.txt"}
CALL_RE = re.compile(r"3ds/tools/([A-Za-z0-9_]+\.(?:sh|py))")
MAX_BYTES = 2 * 1024 * 1024


def parse_list(path):
    rows, errors = {}, []
    with open(path, encoding="utf-8", errors="replace") as f:
        for n, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = [p.strip() for p in line.split("|")]
            if len(parts) != 5:
                errors.append("FAIL line %d: need 5 fields (NAME | kind | owner | purpose | test), got %d" % (n, len(parts)))
                continue
            name, kind, owner, purpose, test = parts
            if kind not in KINDS:
                errors.append("FAIL line %d %s: kind '%s' is not one of %s" % (n, name, kind, " ".join(sorted(KINDS))))
            if not owner or not purpose or not test:
                errors.append("FAIL line %d %s: owner, purpose and test must be set" % (n, name))
            if name in rows:
                errors.append("FAIL line %d %s: duplicate NAME" % (n, name))
            rows[name] = (kind, owner, purpose, test)
    return rows, errors


def scan_names(root):
    """Named layers that occur as whole words in 3ds/tools or 3ds/tests (this checker and its list excluded)."""
    found = set()
    pats = {nm: re.compile(r"\b%s\b" % nm) for nm in NAMES}
    for sub in ("3ds/tools", "3ds/tests"):
        base = os.path.join(root, sub)
        for dp, dn, fn in os.walk(base):
            dn[:] = [d for d in dn if d != "__pycache__"]
            for name in fn:
                if name in SELF_FILES or name.endswith(".pyc"):
                    continue
                p = os.path.join(dp, name)
                try:
                    if os.path.getsize(p) > MAX_BYTES:
                        continue
                    text = open(p, encoding="utf-8", errors="ignore").read()
                except OSError:
                    continue
                for nm, pat in pats.items():
                    if nm not in found and pat.search(text):
                        found.add(nm)
    return found


def called_scripts(root):
    """(basename, caller) for each 3ds/tools script named by a caller file."""
    out = []
    for c in CALLERS:
        p = os.path.join(root, c)
        if not os.path.isfile(p):
            continue
        text = open(p, encoding="utf-8", errors="ignore").read()
        for base in sorted(set(CALL_RE.findall(text))):
            out.append((base, c))
    return out


def check(root, list_path):
    fails, warns = [], []
    if not os.path.isfile(list_path):
        print("FAIL no layer list: %s" % list_path)
        return 1
    rows, errors = parse_list(list_path)
    fails.extend(errors)
    for name, (kind, owner, purpose, test) in sorted(rows.items()):
        if test == "NOTEST":
            if kind == "cache":
                fails.append("FAIL %s: a cache with no cachecheck (test NOTEST)" % name)
            else:
                warns.append("WARN NOTEST %s" % name)
            continue
        tp = os.path.join(root, test)
        if not os.path.isfile(tp):
            fails.append("FAIL %s: test file does not exist: %s" % (name, test))
        elif kind == "cache" and "cachecheck" not in open(tp, encoding="utf-8", errors="ignore").read().lower():
            fails.append("FAIL %s: a cache with no cachecheck in %s" % (name, test))
    comps = {}
    for nm in sorted(scan_names(root)):
        comps[nm] = "named layer in 3ds/tools or 3ds/tests"
    for base, caller in called_scripts(root):
        if not os.path.isfile(os.path.join(root, "3ds", "tools", base)):
            fails.append("FAIL %s: %s calls a script that does not exist" % (caller, base))
        comps[base] = "called by " + caller
    for name, why in sorted(comps.items()):
        if name not in rows:
            fails.append("FAIL %s: component (%s) has no line in %s" % (name, why, os.path.relpath(list_path, root)))
    for w in warns:
        print(w)
    for f in fails:
        print(f)
    print("pipe_layers: %d components, %d listed, %d NOTEST (warning), %d FAIL" % (len(comps), len(rows), len(warns), len(fails)))
    return 1 if fails else 0


def main(argv):
    if not argv or argv[0] != "check":
        print("usage: pipe_layers.py check [--root DIR] [--list FILE]", file=sys.stderr)
        return 2
    root, lst = ROOT, None
    rest = argv[1:]
    while rest:
        if rest[0] == "--root" and len(rest) > 1:
            root, rest = rest[1], rest[2:]
        elif rest[0] == "--list" and len(rest) > 1:
            lst, rest = rest[1], rest[2:]
        else:
            print("usage: pipe_layers.py check [--root DIR] [--list FILE]", file=sys.stderr)
            return 2
    root = os.path.abspath(root)
    if lst is None:
        lst = os.path.join(root, "3ds", "logs", "pipe_layers.txt")
    return check(root, lst)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
