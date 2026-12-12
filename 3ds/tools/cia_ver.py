#!/usr/bin/env python3
"""Set the title version of a CIA (TMD and ticket) in place.

makerom -ver keeps only the major (bits 10-15) and micro (bits 0-3) of the 16-bit version and sets the minor to 0, so a
build number is not a monotonic title version through it (8244 gives 8196, below an installed 8205). AM refuses a lower
version than the installed one. This tool writes the whole 16-bit value into the TMD header and the ticket.
Usage: cia_ver.py FILE.cia VERSION   (VERSION 1..65535). It reads the values back and fails if they differ.
"""
import os
import shutil
import struct
import sys


def al(x):
    return (x + 63) & ~63


def patch(path, ver):
    if not 0 < ver < 65536:
        raise SystemExit(f"cia_ver: version {ver} is outside 1..65535")
    tmp = path + ".ver"  # the CIA is owned by root (the build container): write a copy, then replace the file
    shutil.copyfile(path, tmp)
    with open(tmp, "r+b") as f:
        hdr = f.read(0x18)
        hs, _ty, _cv, cc, ts, _ms, _mt = struct.unpack("<IHHIIII", hdr)[0:7]
        tik = al(al(hs) + cc)
        tmd = tik + al(ts)
        for name, off in (("ticket", tik + 0x1E6), ("tmd", tmd + 0x140 + 0x9C)):
            f.seek(off)
            f.write(struct.pack(">H", ver))
        for name, off in (("ticket", tik + 0x1E6), ("tmd", tmd + 0x140 + 0x9C)):
            f.seek(off)
            got = struct.unpack(">H", f.read(2))[0]
            if got != ver:
                raise SystemExit(f"cia_ver: {name} version reads {got}, wanted {ver}")
    os.replace(tmp, path)
    return ver


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    print(f"cia_ver: title version {patch(sys.argv[1], int(sys.argv[2]))} in {sys.argv[1]}")
