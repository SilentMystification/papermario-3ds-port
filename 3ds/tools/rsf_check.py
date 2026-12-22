#!/usr/bin/env python3
"""rsf_check.py: the two CIA header specs (host test, nd_host_test.sh).

Checks:
  - 3ds/rsf/pm64.rsf (the N3DS header) is the pinned original (sha1), so the default CIA is unchanged.
  - 3ds/rsf/pm64_o3ds.rsf has none of the New 3DS keys and every other key line of pm64.rsf, in the same order.
  - 3ds/CMakeLists.txt selects the rsf, the product code, the unique ID (0xFD960 / 0xFD961) and the file name per PM_HEADER,
    with the default n3ds, and fails on any other value.
  - 3ds/build.sh maps PM_HEADER to the file name (pm_3ds.cia / pm_3ds_o3ds.cia) and passes it to CMake.
  - 3ds/tools/build_key.py adds a key line for o3ds only.
Exit 0 on pass, 1 on the first fail (all fails are printed). Run from the repo root: python3 3ds/tools/rsf_check.py
"""
import hashlib
import os
import re
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
NEW3DS_KEYS = ("SystemModeExt", "CpuSpeed", "EnableL2Cache", "CanAccessCore2")
PM64_SHA1 = "0a24402aec5b84c879c57de8fc613df7b32dca00"  # the N3DS rsf (PIPE11: EnableCompress false; was 7a6b7a8c before PIPE11)

fails = []


def read(rel):
    with open(os.path.join(ROOT, rel), encoding="utf-8") as f:
        return f.read()


def key_lines(text):
    out = []
    for line in text.splitlines():
        s = line.strip()
        if not s or s.startswith("#"):
            continue
        m = re.match(r"^([A-Za-z][A-Za-z0-9]*)\s*:", s)
        if m and not s.startswith("-"):
            out.append(m.group(1))
    return out


def check(cond, msg):
    if not cond:
        fails.append(msg)


def main():
    n3 = read("3ds/rsf/pm64.rsf")
    o3 = read("3ds/rsf/pm64_o3ds.rsf")
    check(hashlib.sha1(n3.encode("utf-8")).hexdigest() == PM64_SHA1, "pm64.rsf changed (the N3DS CIA must stay as it was)")
    n3_keys = key_lines(n3)
    o3_keys = key_lines(o3)
    for k in NEW3DS_KEYS:
        check(k in n3_keys, "pm64.rsf lacks %s" % k)
        check(k not in o3_keys, "pm64_o3ds.rsf still has %s" % k)
    check(o3_keys == [k for k in n3_keys if k not in NEW3DS_KEYS],
          "pm64_o3ds.rsf key lines differ from pm64.rsf beyond the New 3DS keys")
    check("SystemMode " in o3 or "SystemMode  " in o3, "pm64_o3ds.rsf has no SystemMode (64MB)")
    cm = read("3ds/CMakeLists.txt")
    check('set(PM_HEADER "n3ds" CACHE STRING' in cm, "CMakeLists: PM_HEADER default is not n3ds")
    check('PM_CIA_RSF "${CMAKE_CURRENT_SOURCE_DIR}/rsf/pm64.rsf"' in cm, "CMakeLists: n3ds rsf is not rsf/pm64.rsf")
    check('PM_CIA_RSF "${CMAKE_CURRENT_SOURCE_DIR}/rsf/pm64_o3ds.rsf"' in cm, "CMakeLists: o3ds rsf is not rsf/pm64_o3ds.rsf")
    check('set(PM_CIA_UID "0xFD960")' in cm and 'set(PM_CIA_UID "0xFD961")' in cm, "CMakeLists: unique IDs 0xFD960/0xFD961 missing")
    check('set(PM_CIA_FILE "pm_3ds.cia")' in cm and 'set(PM_CIA_FILE "pm_3ds_o3ds.cia")' in cm, "CMakeLists: CIA file names missing")
    check("FATAL_ERROR \"PM_HEADER must be n3ds or o3ds" in cm, "CMakeLists: an unknown PM_HEADER is not refused")
    bs = read("3ds/build.sh")
    check("PM_HEADER=${PM_HEADER:-n3ds}" in bs, "build.sh: PM_HEADER default is not n3ds")
    check("n3ds) CIA_NAME=pm_3ds.cia ;; o3ds) CIA_NAME=pm_3ds_o3ds.cia ;;" in bs, "build.sh: CIA_NAME mapping missing")
    check("-DPM_HEADER=$PM_HEADER_V" in bs, "build.sh: CMake does not get -DPM_HEADER")
    bk = read("3ds/tools/build_key.py")
    check('E.get("PM_HEADER") == "o3ds"' in bk and '"header o3ds"' in bk, "build_key.py: no o3ds key line")
    for m in fails:
        print("FAIL rsf_check: " + m)
    if fails:
        return 1
    print("rsf_check: OK (N3DS rsf pinned, O3DS rsf without the New 3DS keys, PM_HEADER wiring)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
