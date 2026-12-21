#!/usr/bin/env python3
"""Title version of one package run (S9). full and lite share one title id; AM refuses a title version equal to or lower
than the installed one (devupdate.py error 26). So every package run writes a version above every earlier run:
  new = max(counter, version of the source CIA) + 1, then counter = new (the counter file is in build3ds/out/pkg, never committed).
The package copy gets the new version (cia_ver.patch writes the ticket and TMD, and the copy is read back).

Usage:
  pkg_version.py bump SRC_CIA DST_CIA COUNTER     prints the new version
  pkg_version.py --selftest                       synthetic CIA layouts; no ROM, no build
"""
import os
import shutil
import struct
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cia_ver  # noqa: E402

TIK_VER = 0x1E6
TMD_VER = 0x140 + 0x9C


def offsets(f):
    """(ticket offset, TMD offset) of a CIA file object, the layout of cia_ver.patch."""
    f.seek(0)
    hs, _ty, _cv, cc, ts, _ms, _mt = struct.unpack("<IHHIIII", f.read(0x18))
    tik = cia_ver.al(cia_ver.al(hs) + cc)
    return tik, tik + cia_ver.al(ts)


def read_version(path):
    """The title version as the ticket and the TMD hold it. Raises SystemExit when they differ."""
    with open(path, "rb") as f:
        tik, tmd = offsets(f)
        vals = []
        for off in (tik + TIK_VER, tmd + TMD_VER):
            f.seek(off)
            vals.append(struct.unpack(">H", f.read(2))[0])
    if vals[0] != vals[1]:
        raise SystemExit("pkg_version: ticket version %d and TMD version %d differ" % (vals[0], vals[1]))
    return vals[0]


def check_increase(prev, new):
    """A new title version must be strictly above the previous one (equal or lower is refused)."""
    if new <= prev:
        raise SystemExit("pkg_version: version %d is not above %d (AM refuses it)" % (new, prev))
    return new


def next_version(counter, cur):
    """The version for this run: above the counter (last run) and above the source CIA. Stores it in the counter file."""
    last = 0
    if os.path.exists(counter):
        with open(counter) as f:
            txt = f.read().strip()
        last = int(txt) if txt else 0
    new = max(last, cur) + 1
    if new > 65535:
        raise SystemExit("pkg_version: version %d is outside 1..65535" % new)
    check_increase(max(last, cur), new)
    d = os.path.dirname(os.path.abspath(counter))
    os.makedirs(d, exist_ok=True)
    fd, tmp = tempfile.mkstemp(dir=d, prefix=".pkg_ver_")
    with os.fdopen(fd, "w") as f:
        f.write("%d\n" % new)
    os.replace(tmp, counter)
    return new


def bump(src, dst, counter):
    """Copies src to dst with the next version; reads it back. Returns the version."""
    cur = read_version(src)
    new = next_version(counter, cur)
    shutil.copyfile(src, dst)
    cia_ver.patch(dst, new)
    got = read_version(dst)
    if got != new:
        raise SystemExit("pkg_version: copy reads %d, wanted %d" % (got, new))
    return new


def make_cia(path, ver):
    """A synthetic CIA with the header, ticket and TMD layout of cia_ver.patch (seeded zero bytes)."""
    buf = bytearray(0x3000)
    struct.pack_into("<IHHIIII", buf, 0, 0x2020, 0, 0, 0, 0x240, 0, 0)
    tik, tmd = offsets_of(buf)
    struct.pack_into(">H", buf, tik + TIK_VER, ver)
    struct.pack_into(">H", buf, tmd + TMD_VER, ver)
    with open(path, "wb") as f:
        f.write(buf)


def offsets_of(buf):
    hs, _ty, _cv, cc, ts, _ms, _mt = struct.unpack_from("<IHHIIII", buf, 0)
    tik = cia_ver.al(cia_ver.al(hs) + cc)
    return tik, tik + cia_ver.al(ts)


def selftest():
    import random
    bad = 0
    d = tempfile.mkdtemp(prefix="pkgver_")
    try:
        src = os.path.join(d, "src.cia")
        make_cia(src, 8205)
        counter = os.path.join(d, "out", "title_version.txt")
        if read_version(src) != 8205:
            print("FAIL pkg_version selftest: read_version of a synthetic CIA"); bad += 1
        # two packages of two variants from one source state: strictly increasing versions
        vers = []
        for name in ("full-n3ds", "lite-n3ds", "lite-o3ds", "full-o3ds"):
            dst = os.path.join(d, name + ".cia")
            vers.append(bump(src, dst, counter))
            if read_version(dst) != vers[-1]:
                print("FAIL pkg_version selftest: %s copy version" % name); bad += 1
        if not all(b > a for a, b in zip(vers, vers[1:])) or vers[0] <= 8205:
            print("FAIL pkg_version selftest: versions not strictly increasing %s" % vers); bad += 1
        # seeded fault: equal versions are refused (a naive copy of the source version would fail here)
        try:
            check_increase(vers[-1], vers[-1])
            print("FAIL pkg_version selftest: equal version accepted"); bad += 1
        except SystemExit:
            pass
        try:
            check_increase(vers[-1], vers[-1] - 1)
            print("FAIL pkg_version selftest: lower version accepted"); bad += 1
        except SystemExit:
            pass
        # a counter above the source wins; a corrupt TMD version is refused
        with open(counter, "w") as f:
            f.write("9000\n")
        dst = os.path.join(d, "after.cia")
        if bump(src, dst, counter) != 9001:
            print("FAIL pkg_version selftest: counter above source not used"); bad += 1
        make_cia(os.path.join(d, "bad.cia"), 77)
        with open(os.path.join(d, "bad.cia"), "r+b") as f:
            tik, tmd = offsets_of(bytearray(f.read()))
            f.seek(tmd + TMD_VER)
            f.write(struct.pack(">H", 78))
        try:
            read_version(os.path.join(d, "bad.cia"))
            print("FAIL pkg_version selftest: ticket and TMD disagree accepted"); bad += 1
        except SystemExit:
            pass
        _ = random  # seeds are fixed (zero bytes), no randomness needed
    finally:
        shutil.rmtree(d, ignore_errors=True)
    print("pkg_version selftest: versions %s, bad %d" % (vers, bad))
    return 1 if bad else 0


def main(argv):
    if argv[:1] == ["--selftest"]:
        return selftest()
    if len(argv) == 4 and argv[0] == "bump":
        print(bump(argv[1], argv[2], argv[3]))
        return 0
    print(__doc__, file=sys.stderr)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
