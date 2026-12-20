#!/usr/bin/env python3
# ROOTOWN: checker of dockeruser.sh. A docker run that mounts the project folder read-write must pass --user, or chown its
# project outputs at exit (a "chown" in the 25 lines after the run). Read-only mounts (":ro") and named volumes are not checked.
import re
import sys

PROJ = re.compile(r'ROOT|\$w\b|\$\(pwd|\$OUT|wpath|\$HSR|\$TMPE|\$GK0|\$GE\b|\$D/')
MOUNT = re.compile(r'-v\s+"?([^\s"]+)"?')


def logical_runs(lines):
    """Yields (line number, logical command text, window text) for each docker run line that is not a comment."""
    for i, ln in enumerate(lines):
        if ln.lstrip().startswith("#") or "docker run" not in ln:
            continue
        cmd, j = ln, i
        while cmd.rstrip().endswith("\\") and j + 1 < len(lines):
            j += 1
            cmd = cmd.rstrip()[:-1] + " " + lines[j].strip()
        window = "\n".join(lines[i:i + 26])
        yield i + 1, cmd, window


def check_text(name, text):
    bad = []
    for num, cmd, window in logical_runs(text.split("\n")):
        rw = []
        for m in MOUNT.finditer(cmd):
            spec = m.group(1)
            if spec.endswith(":ro") or ":ro:" in spec:
                continue
            host = spec.split(":")[0]
            if PROJ.search(host):
                rw.append(spec)
        if not rw:
            continue
        if "--user" in cmd or "chown" in window:
            continue
        bad.append("FAIL %s:%d: docker run mounts the project read-write (%s) without --user and without a chown" % (name, num, rw[0]))
    return bad


SEED = '''#!/bin/sh
MSYS_NO_PATHCONV=1 docker run --rm -v "$ROOT:/w" -w /w pm3ds-host:1 sh -c 'true'
'''
GOOD = '''#!/bin/sh
MSYS_NO_PATHCONV=1 docker run --rm --user "$(id -u):$(id -g)" -v "$ROOT:/w" -w /w pm3ds-host:1 sh -c 'true'
MSYS_NO_PATHCONV=1 docker run --rm -v "$(pwd)/$OUT:/out" pm3ds-host:1 sh -c 'trap "chown -R 1:1 /out" EXIT; true'
MSYS_NO_PATHCONV=1 docker run --rm -v $AVOL:/a:ro -v "$w:/w:ro" pm3ds-host:1 sh -c 'true'
'''


def main(argv):
    if argv[:1] == ["--selftest"]:
        if not check_text("seed", SEED):
            print("dockeruser selftest: seeded line without --user was not caught")
            return 1
        if check_text("good", GOOD):
            print("dockeruser selftest: a good line was flagged: %s" % check_text("good", GOOD))
            return 1
        print("dockeruser selftest: ok (seed caught, good lines pass)")
        return 0
    bad = []
    for name in argv:
        with open(name, encoding="utf-8", errors="replace") as f:
            bad += check_text(name, f.read())
    for b in bad:
        print(b)
    print("dockeruser: %d files, %d failing docker runs" % (len(argv), len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
