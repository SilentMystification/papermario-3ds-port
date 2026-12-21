#!/usr/bin/env python3
"""push_data_test.py: host test of push_data.py with a fake devlink (push_data_stub.py). No ROM, no console, no build of the converter.
Seeds: PC data folder with shape (2 files) and arr (1 file), manifest rom 0244636c, item 0 fmt 2, item 1 fmt 1.
Cases: all current (no put); console manifest missing (every item, manifest last); stale arr alone (shape skipped, manifest last);
ROM FNV differs (every item); a put refused (manifest not sent). Exit 0 when all pass, 1 on a fail.
Seeded fault: sh 3ds/tools/push_data_test.sh runs a copy of push_data.py without the manifest put, which must fail."""
import os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
PUSH = os.environ.get("PD_PUSH", os.path.join(HERE, "push_data.py"))
STUB = os.path.join(HERE, "push_data_stub.py")
W = os.path.join(ROOT, "build3ds", "out", "push_data_test")
fails = 0


def check(cond, msg):
    global fails
    if not cond:
        print("FAIL " + msg)
        fails += 1


def seed_pc(out):
    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(os.path.join(out, "shape"))
    os.makedirs(os.path.join(out, "arr"))
    for n in ("a.nds", "b.nds"):
        open(os.path.join(out, "shape", n), "wb").write(b"shape-" + n.encode())
    open(os.path.join(out, "arr", "c.bin"), "wb").write(b"arr-bytes")
    open(os.path.join(out, "manifest.txt"), "w", newline="\n").write("rom 0x0244636c\nitem 0 2\nitem 1 1\n")


def console(path, text):
    if text is None:
        return None
    open(path, "w", newline="\n").write(text)
    return path


def run_case(name, console_text, fail_put="", fnv_console=None):
    out = os.path.join(W, name)
    seed_pc(out)
    log = os.path.join(W, name + ".log")
    if os.path.exists(log):
        os.remove(log)
    man = console(os.path.join(W, name + "_console.txt"), console_text)
    env = dict(os.environ, PD_LOG=log, PD_MANIFEST=man or "", PD_FAIL_PUT=fail_put)
    r = subprocess.run([sys.executable, PUSH, "192.0.2.1", "--no-make", "--out", out, "--devlink", "%s %s" % (sys.executable, STUB)],
                       capture_output=True, text=True, env=env)
    calls = open(log).read().splitlines() if os.path.exists(log) else []
    puts = [c for c in calls if c.startswith("files put")]
    return r, puts, r.stdout


def main():
    os.makedirs(W, exist_ok=True)
    cur = "rom 0x0244636c\nitem 0 2\nitem 1 1\n"

    r, puts, out = run_case("all_current", cur)
    check(r.returncode == 0 and puts == [], "all current: no put (rc %d puts %s)" % (r.returncode, puts))
    check("current shape" in out and "current arr" in out and "manifest current" in out, "all current: lines")

    r, puts, out = run_case("missing", None)
    check(r.returncode == 0, "missing manifest: rc %d" % r.returncode)
    check(len(puts) == 4 and puts[-1].endswith("--dest data") and "manifest.txt" in puts[-1],
          "missing manifest: 4 item puts then manifest last (%s)" % puts)
    check(all("--dest data/" in p for p in puts[:3]), "missing manifest: item puts go to data/<item>")

    r, puts, out = run_case("stale_arr", "rom 0x0244636c\nitem 0 2\nitem 1 9\n")
    check(r.returncode == 0, "stale arr: rc %d" % r.returncode)
    check(not any("--dest data/shape" in p for p in puts), "stale arr: shape skipped (%s)" % puts)
    check(len(puts) == 2 and "--dest data/arr" in puts[0] and "manifest.txt" in puts[-1] and puts[-1].endswith("--dest data"),
          "stale arr: arr alone then manifest last (%s)" % puts)
    check("pushed arr" in out and "current shape" in out, "stale arr: lines")

    r, puts, out = run_case("rom_differs", "rom 0x00000001\nitem 0 2\nitem 1 1\n")
    check(r.returncode == 0 and any("--dest data/shape" in p for p in puts) and any("--dest data/arr" in p for p in puts),
          "rom differs: every item pushed (%s)" % puts)

    r, puts, out = run_case("put_refused", None, fail_put="c.bin")
    check(r.returncode == 1 and not any("manifest.txt" in p for p in puts), "put refused: rc 1 and manifest not sent (%s)" % puts)

    if fails == 0:
        print("push_data_test ok (current, missing, stale item alone, rom differs, refused put)")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
