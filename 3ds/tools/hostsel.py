#!/usr/bin/env python3
"""HOSTSEL: one result cache per host test unit of nd_host_test.sh (the inline block, each host.d script).

Store: <root>/<16 hex of sha1(K0 of the unit)>/<16 hex of sha1(full key)>/ with key.txt, reads.txt, out.txt, out.sha1.
K0 (nd_host_test.sh writes it, the unit name is added here): hostsel version, image, assets, the trace tool, the runner
(hostd_unit.sh and host_prep.sh). It holds no path list and no script hash: a unit's inputs are its traced reads only.
Traced reads (3ds/tools/readtrace.c, RT_KINDS=1): a file (its content id from host_in.txt), a folder listed or opened
("<dir>/", "./" for the root: the sha1 of the names of its children in host_in.txt), and a failed open or probe ("!<path>":
the id of the path now, "-" when it is absent, so a file created later misses). A "@<path>" read is a file below the shared
/tmp/gconv: it adds the reads of the prep step (prep log). Only a passing unit is stored.
Cache safety (docs/handoff/plan_buildspeed.md): every lookup recomputes the full key of each stored read list and needs key.txt
equal and out.sha1 equal to the sha1 of out.txt and reads.txt; a failed entry is removed. A new entry is a temp folder, one rename.
Usage:
  hostsel.py lookup <root> <k0 file> <host_in.txt> <units file> <hits out>   one line "<unit>\\t<entry dir>" per hit
  hostsel.py store <root> <k0 file> <host_in.txt> <list> [prep log]          list lines: unit, trace log, out file, must, needs
  hostsel.py selftest                                                        seeded faults (host.d/hostsel.sh)
"""
import hashlib, os, shutil, subprocess, sys, tempfile, time

KEEP = 4  # read states kept per unit K0
VER = "hostsel v2"


def sha1(b):
    return hashlib.sha1(b).hexdigest()


def load_ids(p):
    ids = {}
    with open(p, encoding="utf-8", newline="") as f:
        for ln in f:
            ln = ln.rstrip("\r\n")
            if "\t" in ln:
                k, v = ln.split("\t", 1)
                ids[k] = v
    return ids


_dirs_cache = {}


def dir_index(ids):
    """Folder name -> set of the child names in ids ("./" is the root). Built once per id map."""
    key = id(ids)
    if key in _dirs_cache:
        return _dirs_cache[key][1]
    idx = {}
    for p in ids:
        parts = p.split("/")
        for i in range(len(parts)):
            parent = "/".join(parts[:i]) + "/" if i else "./"
            idx.setdefault(parent, set()).add(parts[i])
    _dirs_cache[key] = (ids, idx)  # keeps ids alive, so its id() is not reused
    return idx


def k0_of(k0, unit):
    """K0 of a unit: the K0 text of nd_host_test.sh and the unit name. No path list (a new or removed file of the tree is
    seen through the traced reads only)."""
    return k0.rstrip("\n") + "\nunit " + unit


def value_of(t, ids, dirs):
    if t.endswith("/"):
        return "d:" + sha1("\n".join(sorted(dirs.get(t, ()))).encode("utf-8"))
    if t.startswith("!"):
        return ids.get(t[1:], "-")
    return ids.get(t, "-")


def full_key(k0u, reads, ids):
    dirs = dir_index(ids)
    return k0u + "\nreads\n" + "\n".join("%s\t%s" % (t, value_of(t, ids, dirs)) for t in reads)


def keep_read(t, ids):
    """A trace token that is an input: a listed file, a folder, a failed probe, a /tmp/gconv read. A file the unit made
    itself (not in the tar list) is no input."""
    return t.endswith("/") or t.startswith(("!", "@")) or t in ids


def entry_ok(d, key):
    try:
        if open(os.path.join(d, "key.txt"), "rb").read().decode("utf-8") != key:
            return False
        want = open(os.path.join(d, "out.sha1"), encoding="utf-8").read().strip()
        got = sha1(open(os.path.join(d, "out.txt"), "rb").read() + b"\0" + open(os.path.join(d, "reads.txt"), "rb").read())
        return want == got
    except (OSError, UnicodeDecodeError):
        return False


def lookup_unit(root, k0u, ids):
    """The entry dir of a hit, else None. A candidate whose full key names it but fails its check is removed."""
    kd = os.path.join(root, sha1(k0u.encode("utf-8"))[:16])
    if not os.path.isdir(kd):
        return None
    for c in sorted(os.listdir(kd)):
        cd = os.path.join(kd, c)
        if ".tmp." in c or not os.path.isfile(os.path.join(cd, "reads.txt")):
            continue
        try:
            reads = [l for l in open(os.path.join(cd, "reads.txt"), encoding="utf-8").read().split("\n") if l]
        except (OSError, UnicodeDecodeError):
            continue
        key = full_key(k0u, reads, ids)
        d = os.path.join(kd, sha1(key.encode("utf-8"))[:16])
        if not os.path.isdir(d):
            continue
        if entry_ok(d, key):
            return d
        print("hostsel: entry %s failed its check (key or file hash), removed" % d, file=sys.stderr)
        shutil.rmtree(d, ignore_errors=True)
    return None


def log_paths(log):
    """The trace tokens of a log (None when the log is missing). Field 2 of each line: a path, "<dir>/", "!<path>" or
    "@<path>" (a read below the shared /tmp/gconv)."""
    try:
        txt = open(log, encoding="utf-8", errors="replace").read()
    except OSError:
        return None
    return set(l.split("\t", 1)[1] for l in txt.split("\n") if "\t" in l)


def store_unit(root, k0u, ids, log, out, must=None, extra=(), prep=None):
    """Stores a passing unit. (None, 0) when its trace is missing or lacks <must> (the unit's own script): a broken trace.
    HSDEP: the reads of the units it needs (extra logs) join its key; a unit (or a needed unit) that opened a file below the
    shared /tmp/gconv ("@" paths) also gets the reads of the prep step that made it (prep log; missing prep log: not stored)."""
    own = log_paths(log)
    if own is None:
        return None, 0
    if must and must not in own:
        return None, 0
    allp = set(own)
    for x in extra:
        xp = log_paths(x)
        if xp is None:
            return None, 0
        allp |= xp
    if any(q.startswith("@") for q in allp):
        pp = log_paths(prep) if prep else None
        if pp is None:
            return None, 0
        allp |= pp
    # PIPE12: a read of a file that the key does not hold (not in host_in, not made by the unit) is an input this key misses.
    # Such a unit is never stored: every run of it runs (-1 is the return, not a fault). A file the unit made lives below build3ds/
    # (the output folders) or does not exist on the host, so it is no input.
    outside = sorted(t for t in allp if not keep_read(t, ids) and not t.startswith(("@", "!", "build3ds/")) and os.path.isfile(t))
    if outside:
        print("HOSTSEL NOSTORE: %s reads %s, a tree file the key does not hold. Not stored (the unit runs every time)." % (k0u.split("\n")[-1], outside[0]))
        return None, -1
    reads = sorted(t for t in allp if keep_read(t, ids))
    key = full_key(k0u, reads, ids)
    kd = os.path.join(root, sha1(k0u.encode("utf-8"))[:16])
    d = os.path.join(kd, sha1(key.encode("utf-8"))[:16])
    os.makedirs(kd, exist_ok=True)
    t = tempfile.mkdtemp(prefix=".tmp.", dir=kd)
    rd = "\n".join(reads).encode("utf-8")
    ob = open(out, "rb").read()
    open(os.path.join(t, "reads.txt"), "wb").write(rd)
    open(os.path.join(t, "out.txt"), "wb").write(ob)
    open(os.path.join(t, "key.txt"), "wb").write(key.encode("utf-8"))
    open(os.path.join(t, "out.sha1"), "w").write(sha1(ob + b"\0" + rd))
    for attempt in range(8):  # Windows: the rename fails when another run holds d open or stores the same unit at the same time
        shutil.rmtree(d, ignore_errors=True)
        try:
            os.rename(t, d)
            break
        except OSError:
            try:
                same = open(os.path.join(d, "key.txt"), "rb").read() == key.encode("utf-8")
            except OSError:
                same = False
            if same:  # another run stored the same unit with the same key: keep it
                shutil.rmtree(t, ignore_errors=True)
                break
            if attempt == 7:
                raise
            time.sleep(0.25)
    olds = sorted((e for e in os.listdir(kd) if ".tmp." not in e), key=lambda e: os.path.getmtime(os.path.join(kd, e)), reverse=True)
    for e in olds[KEEP:]:
        shutil.rmtree(os.path.join(kd, e), ignore_errors=True)
    return d, len(reads)


def selftest():
    # FAST1 HSFIX: a fixed folder (a random mkdtemp name is a new created path on every run: the unit never hit)
    r = os.path.join(tempfile.gettempdir(), 'hostsel_selftest')
    shutil.rmtree(r, ignore_errors=True); os.makedirs(r)
    try:
        ids = {"a.c": "b:1", "b.h": "b:2", "u.c": "b:3", "sub/x.h": "b:6"}
        log = os.path.join(r, "log"); out = os.path.join(r, "out")
        # a.c, b.h: files; sub/: a folder listed; !inc/probe.h: a failed probe; made.o: made by the unit (no input)
        open(log, "w").write("cc1\ta.c\nsh\tb.h\nsh\tmade.o\nsh\tsub/\nsh\t!inc/probe.h\n")
        open(out, "w").write("unit ok\n")
        root = os.path.join(r, "hs"); k0u = k0_of("K v2", "t1")
        def look(i, k=k0u):
            return lookup_unit(root, k, i)
        def chk(c, msg):
            if not c:
                raise SystemExit("hostsel FAIL: " + msg)
        chk(look(ids) is None, "hit on an empty store")
        d, n = store_unit(root, k0u, ids, log, out)
        chk(n == 4, "reads %d, want 4 (a.c b.h sub/ !inc/probe.h; made.o is no input)" % n)
        chk(look(ids) == d, "no hit after store")
        chk(lookup_unit(root, k0_of("K v2", "t2"), ids) is None, "another unit hit")
        chk(lookup_unit(root, k0_of("K v3", "t1"), ids) is None, "another K0 hit")
        chk(look(dict(ids, **{"u.c": "b:9"})) == d, "an unread file edit missed")
        chk(look(dict(ids, **{"a.c": "b:9"})) is None, "a read file edit hit")
        chk(look({"b.h": "b:2", "u.c": "b:3", "sub/x.h": "b:6"}) is None, "a removed read file hit")
        chk(look(dict(ids, **{"n.c": "b:4"})) == d, "a new unread file at the root missed")
        chk(look(dict(ids, **{"sub/n.h": "b:5"})) is None, "a new file in a listed folder hit")
        chk(look(dict(ids, **{"sub/x.h": "b:7"})) == d, "an edit in a listed folder (names kept) missed")
        chk(look(dict(ids, **{"inc/probe.h": "b:5"})) is None, "a created probed-missing file hit")
        chk(look({"a.c": "b:1", "b.h": "b:2", "sub/x.h": "b:6"}) == d, "a deleted unread file missed")
        open(os.path.join(d, "out.txt"), "a").write("X")
        chk(look(ids) is None, "a changed stored byte hit")
        chk(not os.path.isdir(d), "the failed entry stayed")
        d, n = store_unit(root, k0u, ids, log, out)
        chk(store_unit(root, k0u, ids, log, out, "u.c")[0] is None, "a trace without its must file was stored")
        chk(store_unit(root, k0u, ids, log + ".none", out)[0] is None, "a missing trace was stored")
        # HSDEP: a needed unit's reads and the prep reads (for "@" paths) join the key
        xlog = os.path.join(r, "xlog"); plog = os.path.join(r, "plog"); glog = os.path.join(r, "glog")
        open(xlog, "w").write("cc1\tu.c\n"); open(plog, "w").write("cc1\tp.h\n"); open(glog, "w").write("cc1\ta.c\nsh\t@nd_gfx_tab.o\n")
        ids2 = dict(ids, **{"p.h": "b:7"}); k2 = k0_of("K v2", "t4")
        d2, n2 = store_unit(root, k2, ids2, log, out, None, [xlog], plog)
        chk(n2 == 5, "needs: reads %d, want 5 (a.c b.h sub/ !inc/probe.h + u.c of the needed unit)" % n2)
        chk(lookup_unit(root, k2, dict(ids2, **{"u.c": "b:9"})) is None, "an edit read only by the needed unit hit")
        k3 = k0_of("K v2", "t3")
        d3, n3 = store_unit(root, k3, ids2, glog, out, None, [], plog)
        chk(n3 == 3, "prep: reads %d, want 3 (@nd_gfx_tab.o a.c p.h)" % n3)
        chk(lookup_unit(root, k3, dict(ids2, **{"p.h": "b:9"})) is None, "an edit read only by the /tmp/gconv prep hit")
        chk(store_unit(root, k3, ids2, glog, out, None, [], plog + ".none")[0] is None, "a unit with @ reads was stored without the prep log")
        chk(store_unit(root, k2, ids2, log, out, None, [xlog + ".none"], plog)[0] is None, "a unit was stored without its needed unit's log")
        d, n = store_unit(root, k0u, ids, log, out)
        open(os.path.join(d, "reads.txt"), "a").write("\nu.c")
        chk(lookup_unit(root, k0u, ids) is None, "a changed read list hit")
    finally:
        shutil.rmtree(r, ignore_errors=True)
    print("hostsel ok (empty, store, hit, unit, K0, unread hit, read miss, removed read, root and folder files, probe, byte, must, no trace, needs, prep, read list)")
    nested_selftest()


def nested_selftest():
    """PIPE12: the read list of a unit is the real include closure (gcc -MM, the same reads the trace logs). A header that the
    unit reaches only through a nested include is in the key: its edit misses (the unit reruns, a stale entry is caught). A tree
    file the closure does not read (an unread file of the tree) hits. A tree file read but not in the key is never stored."""
    gcc = shutil.which("gcc")
    if not gcc:
        print("hostsel nested: gcc missing, case skipped")
        return
    cwd = os.getcwd()
    r = tempfile.mkdtemp(prefix="hostsel_nest_")
    try:
        files = {"n/a.c": '#include "b.h"\nint main(void) { return 0; }\n', "n/b.h": '#include "c.h"\n',
                 "n/c.h": "#define C_VAL 1\n", "n/u.c": "int u;\n", "n/outside.txt": "read, not in the key\n"}
        for p, txt in files.items():
            os.makedirs(os.path.dirname(os.path.join(r, p)), exist_ok=True)
            open(os.path.join(r, p), "w", encoding="utf-8", newline="\n").write(txt)
        os.chdir(r)
        try:
            mm = subprocess.run([gcc, "-MM", "n/a.c"], capture_output=True, text=True, check=True).stdout
            closure = [t for t in mm.replace("\\\n", " ").split()[1:] if not t.endswith(":")]
            closure = sorted(set(closure) | {"n/a.c"})
            # the key holds every fixture file but n/outside.txt (a tree file the key does not list)
            ids = {p: "b:" + sha1(open(p, "rb").read()) for p in files if p != "n/outside.txt"}
            log = os.path.join(r, "trace.log")
            with open(log, "w", encoding="utf-8", newline="\n") as f:
                for t in closure + ["n/outside.txt"]:
                    f.write("cc1\t%s\n" % t)
            out = os.path.join(r, "out.txt"); open(out, "w").write("unit ok\n")
            root = os.path.join(r, "hs"); k0u = k0_of("K nest", "nest")
            def chk(c, msg):
                if not c:
                    raise SystemExit("hostsel FAIL nested: " + msg)
            # outside read: not stored (the unit runs every time)
            d0, n0 = store_unit(root, k0u, ids, log, out, "n/a.c")
            chk(d0 is None and n0 == -1, "a tree file read outside the key was stored")
            with open(log, "w", encoding="utf-8", newline="\n") as f:
                for t in closure:
                    f.write("cc1\t%s\n" % t)
            d, n = store_unit(root, k0u, ids, log, out, "n/a.c")
            chk(d is not None, "the closure was not stored")
            chk(lookup_unit(root, k0u, ids) == d, "no hit on the unchanged closure")
            chk(lookup_unit(root, k0u, dict(ids, **{"n/u.c": "b:0"})) == d, "an edit outside the closure missed")
            ids_c = dict(ids, **{"n/c.h": "b:" + sha1(b"#define C_VAL 2\n")})
            chk(lookup_unit(root, k0u, ids_c) is None, "a nested header edit (n/c.h, reached through n/b.h) hit: a stale entry")
        finally:
            os.chdir(cwd)
    finally:
        shutil.rmtree(r, ignore_errors=True)
    print("hostsel nested ok (gcc -MM closure: a nested header edit misses, an edit outside it hits, an outside read is not stored)")


def main(a):
    if len(a) >= 2 and a[1] == "selftest":
        selftest(); return 0
    if len(a) == 7 and a[1] == "lookup":
        root, k0, ids, units, hits = a[2], open(a[3], encoding="utf-8").read(), load_ids(a[4]), a[5], a[6]
        with open(hits, "w", encoding="utf-8", newline="\n") as f:
            for u in [l.strip() for l in open(units, encoding="utf-8") if l.strip()]:
                d = lookup_unit(root, k0_of(k0, u), ids)
                if d:
                    f.write("%s\t%s\n" % (u, d))
        return 0
    if len(a) in (6, 7) and a[1] == "store":
        k0, ids = open(a[3], encoding="utf-8").read(), load_ids(a[4])
        prep = a[6] if len(a) == 7 else None
        bad = 0
        for l in open(a[5], encoding="utf-8"):
            f = l.rstrip("\r\n").split("\t")
            u, log, out, must = f[:4]
            extra = [x for x in (f[4].split(",") if len(f) > 4 else []) if x]
            d, n = store_unit(a[2], k0_of(k0, u), ids, log, out, must, extra, prep)
            if d is None and n == -1:
                continue
            if d is None:
                print("HOSTSEL FAULT: the read trace of %s (or of a unit it needs, or of the /tmp/gconv prep) is missing or lacks %s. Nothing stored for it." % (u, must))
                bad = 1
        return bad
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
