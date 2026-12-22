#!/usr/bin/env python3
"""S9 host check of the CIA content (lite gate input). Runs makerom from the build image on the build's ELF twice (the RSF with
EnableCompress true and false), then:
  1. the .code of the compressed NCCH equals the .code of the CIA in the build folder (byte equal, sha256 printed);
  2. the .code of the uncompressed NCCH is makerom's code.bin; the rom_scan gate runs on it (symbols from the link map, vaddr = 0x100000 + offset);
  3. the other ExeFS files (icon, banner, logo) of the compressed NCCH are scanned: a 16+ nonzero-byte match is a FAIL.
No ROM bytes are written. The staged files live in <lane>/cia_check/ (build output, git-ignored).
Usage: cia_check.py --lane build3ds/lane-ASSETS9 [--rom ver/us/baserom.z64] [--root .] [--image pm3ds-build:1]
Exit 0 only when all three checks pass.
"""
import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rom_scan as rs  # noqa: E402

HEADERS = {
    "n3ds": ("3ds/rsf/pm64.rsf", "CTR-P-PM64", "0xFD960", "pm_3ds.cia"),
    "o3ds": ("3ds/rsf/pm64_o3ds.rsf", "CTR-P-PM6O", "0xFD961", "pm_3ds_o3ds.cia"),
}


def exefs_files(path):
    """{name: bytes} of the ExeFS of an NCCH file."""
    d = open(path, "rb").read()
    if d[0x100:0x104] != b"NCCH":
        raise SystemExit("cia_check: %s is not an NCCH" % path)
    eoff = struct.unpack_from("<I", d, 0x1A0)[0] * 0x200
    out = {}
    for i in range(10):
        name, off, size = struct.unpack_from("<8sII", d, eoff + i * 16)
        if size:
            n = name.rstrip(b"\0").decode("ascii", "replace")
            out[n] = d[eoff + 0x200 + off: eoff + 0x200 + off + size]
    return out


def cia_code(cia_path):
    """The .code bytes of a CIA (its ExeFS file header is the entry named .code)."""
    d = open(cia_path, "rb").read()
    p = d.find(b".code\x00\x00\x00")
    if p < 0:
        raise SystemExit("cia_check: no .code entry in %s" % cia_path)
    size = struct.unpack_from("<II", d, p + 8)[1]
    return d[p + 0x200: p + 0x200 + size]


def makerom_ncch(lane, header, compress, out_name, rsf_root):
    rsf_src, code, uid, _cia = HEADERS[header]
    work = os.path.join(lane, "cia_check")
    os.makedirs(work, exist_ok=True)
    txt = open(os.path.join(rsf_root, rsf_src), encoding="utf-8").read()
    want = "true" if compress else "false"
    lines = []
    changed = 0
    for ln in txt.split("\n"):
        if ln.strip().startswith("EnableCompress"):
            ln = "  EnableCompress               : %s" % want
            changed += 1
        lines.append(ln)
    if changed != 1:
        raise SystemExit("cia_check: %s has %d EnableCompress lines" % (rsf_src, changed))
    rsf = os.path.join(work, out_name + ".rsf")
    with open(rsf, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    cmd = ("cd /l/cia_check && makerom -f ncch -o %s.ncch -elf /l/pm_3ds.elf -rsf %s.rsf -icon /l/pm_3ds.smdh "
           "-DAPP_TITLE=PM64 -DAPP_PRODUCT_CODE=%s -DAPP_UNIQUE_ID=%s -DAPP_ROMFS_ROOT=/l/none") % (out_name, out_name, code, uid)
    r = subprocess.run(["docker", "run", "--rm", "--entrypoint", "sh", "-v", os.path.abspath(lane) + ":/l",
                        "pm3ds-build:1", "-c", cmd], capture_output=True, text=True)
    path = os.path.join(work, out_name + ".ncch")
    if r.returncode != 0 or not os.path.exists(path):
        raise SystemExit("cia_check: makerom failed for %s: %s" % (out_name, (r.stdout + r.stderr)[-400:]))
    return path


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--lane", required=True)
    ap.add_argument("--rom", default="ver/us/baserom.z64")
    ap.add_argument("--root", default=".")
    ap.add_argument("--image", default="pm3ds-build:1")
    a = ap.parse_args(argv)
    header = open(os.path.join(a.lane, "header.stamp")).read().strip() or "n3ds"
    cia_name = HEADERS[header][3]
    ok = True
    comp = makerom_ncch(a.lane, header, True, "comp", a.root)
    nocomp = makerom_ncch(a.lane, header, False, "nocomp", a.root)
    # PIPE11: the shipped CIA follows the RSF of the tree (EnableCompress), so the reference is the NCCH of that setting.
    rsf_src = HEADERS[header][0]
    src_comp = any(ln.strip().startswith("EnableCompress") and ln.split(":")[-1].strip() == "true"
                   for ln in open(os.path.join(a.root, rsf_src), encoding="utf-8").read().split("\n"))
    ce = exefs_files(comp if src_comp else nocomp)
    cia_bytes = cia_code(os.path.join(a.lane, cia_name))
    same = ce[".code"] == cia_bytes
    print("cia_check: .code of the shipped %s: %d bytes, sha256 %s; makerom .code (EnableCompress %s): %d bytes, sha256 %s; equal %s"
          % (cia_name, len(cia_bytes), hashlib.sha256(cia_bytes).hexdigest()[:16], "true" if src_comp else "false",
             len(ce[".code"]), hashlib.sha256(ce[".code"]).hexdigest()[:16], same))
    ok &= same
    code_bin = os.path.join(a.lane, "cia_check", "code.bin")
    with open(code_bin, "wb") as f:
        f.write(exefs_files(nocomp)[".code"])
    rom = open(a.rom if os.path.isabs(a.rom) else os.path.join(a.root, a.rom), "rb").read()
    ranges = rs.asset_ranges(a.root)
    committed = rs.committed_files(a.root)
    with open(code_bin, "rb") as f:
        target = f.read()
    counts, _fails = rs.gate_code_bin(rom, ranges, target, os.path.join(a.lane, "pm_3ds.map"), committed,
                                      os.path.join(a.lane, "cia_check", "code_fails.txt"))
    ok &= counts["unattributed"] == 0
    for name, data in sorted(ce.items()):
        if name == ".code":
            continue
        tmp = os.path.join(a.lane, "cia_check", "exefs_" + name)
        with open(tmp, "wb") as f:
            f.write(data)
        count, distinct, skipped, nw, offs, matched = rs.scan_full(rom, ranges, data)
        dense = sum(1 for i in offs if rs.nonzero(data[i:i + rs.WIN]) >= rs.NZ_MIN)
        print("cia_check: exefs %s %d bytes: matches %d, 16+ nonzero %d" % (name, len(data), count, dense))
        ok &= dense == 0
    print("cia_check: %s" % ("OK" if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
