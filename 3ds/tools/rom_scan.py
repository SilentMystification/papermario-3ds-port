#!/usr/bin/env python3
"""S9 gate: count the 64-byte windows of the ROM asset ranges that appear in a build file (.3dsx or .cia).

Asset ranges = the pm_rom_keep segments of 3ds/src/rom_remap.h (the ranges rom_pack.py packs) plus the fill rows of
3ds/src/romfill_tab.c (the ROM bytes of the lite fill blob). Every offset of every range gives one window of WIN bytes.
A window that is constant (one byte value repeated, e.g. zero padding) is skipped and counted apart: any binary holds
such windows, so they say nothing about asset bytes.

The count is the number of offsets in the build file whose WIN bytes equal a non-constant asset window. The gate is 0.
The ROM and the build file are read only; nothing is written.

Usage (repo root or worktree):
  python3 3ds/tools/rom_scan.py --rom ver/us/baserom.z64 build3ds/out/pkg/lite-n3ds/sd/3ds/PaperMario/pm_3ds.3dsx ...
  python3 3ds/tools/rom_scan.py --selftest     (seeded synthetic ROM and files; no ROM bytes are read)
Exit 0 when every file has count <= --max (default 0), else 1.
"""
import argparse
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rom_pack  # noqa: E402

WIN = 64
ROM_DEFAULT = "ver/us/baserom.z64"


def asset_ranges(root):
    """(start, length) of every asset range: keep segments and fill rows, in ROM offsets."""
    _full, _packed, segs, _hb, _hf = rom_pack.read_constants(root)
    rows, _total = rom_pack.fill_rows(root)
    ranges = [(s, ln, "keep%d" % k) for k, (s, ln, _po) in enumerate(segs)]
    ranges += [(off, size, name) for (off, size, _blob), name in zip(rows, fill_names(root))]
    return ranges


def fill_names(root):
    """The symbol name of every fill row of romfill_tab.c, in row order (for the report)."""
    import re
    with open(os.path.join(root, "3ds/src/romfill_tab.c"), "r") as f:
        t = f.read()
    return re.findall(r'\{ "([A-Za-z0-9_]+)", 0x[0-9A-Fa-f]+U, \d+U, \d, \d+U \}', t)


def _bit_bits(n_windows):
    """Bitmap size in bits: a power of two near 8 bits per window, from 2^16 to 2^30."""
    b = 16
    while (1 << b) < n_windows * 8 and b < 30:
        b += 1
    return b


def scan(rom, ranges, target):
    """Return (count, distinct, skipped_const, n_windows) of target offsets whose WIN bytes equal an asset window."""
    count, distinct, skipped, nw, _offs, _m = scan_full(rom, ranges, target)
    return count, distinct, skipped, nw


def scan_full(rom, ranges, target):
    """As scan, plus the target offsets of the matches and the matched windows: {window: (ROM offset, range label)}."""
    rom_len = len(rom)
    n_windows = 0
    for s, ln, *_ in ranges:
        if s < 0 or ln <= 0 or s + ln > rom_len:
            raise ValueError("asset range %08x len %x is outside the ROM" % (s, ln))
        n_windows += max(0, ln - WIN + 1)
    bbits = _bit_bits(n_windows)
    mask = (1 << bbits) - 1
    bitmap = bytearray(1 << (bbits - 3))
    skipped = 0
    # pass 1: bitmap of the hashes of every non-constant asset window
    for s, ln, *_ in ranges:
        for i in range(s, s + ln - WIN + 1):
            w = rom[i:i + WIN]
            if w == w[:1] * WIN:
                skipped += 1
                continue
            h = hash(bytes(w)) & mask
            bitmap[h >> 3] |= 1 << (h & 7)
    # pass 2: target windows whose bit is set are candidates (exact bytes kept; bit hits can be false)
    cand = set()
    for i in range(len(target) - WIN + 1):
        w = bytes(target[i:i + WIN])
        h = hash(w) & mask
        if bitmap[h >> 3] & (1 << (h & 7)):
            cand.add(w)
    if not cand:
        return 0, 0, skipped, n_windows, [], {}
    # pass 3: the asset windows that are really in the candidate set (exact compare, not the hash)
    matched = {}
    for s, ln, lab in [(r[0], r[1], r[2] if len(r) > 2 else "") for r in ranges]:
        for i in range(s, s + ln - WIN + 1):
            w = bytes(rom[i:i + WIN])
            if w in cand and w != w[:1] * WIN and w not in matched:
                matched[w] = (i, lab)
    if not matched:
        return 0, 0, skipped, n_windows, [], matched
    # pass 4: count the target offsets that hold a matched window
    offs = []
    for i in range(len(target) - WIN + 1):
        if bytes(target[i:i + WIN]) in matched:
            offs.append(i)
    return len(offs), len(matched), skipped, n_windows, offs, matched


def elf_sections(elf_path):
    """(name, file offset, size, vaddr) of every section with file bytes, from readelf -S -W."""
    import re
    import subprocess
    out = subprocess.run(["readelf", "-S", "-W", elf_path], capture_output=True, text=True, check=True).stdout
    secs = []
    for line in out.splitlines():
        m = re.match(r"\s*\[\s*\d+\]\s+(\S*)\s+(\S+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s", line)
        if m and m.group(2) != "NOBITS" and int(m.group(5), 16) > 0:
            secs.append((m.group(1), int(m.group(4), 16), int(m.group(5), 16), int(m.group(3), 16)))
    return secs


def elf_symbols(elf_path):
    """Sorted (vaddr, name) of the defined symbols, from nm -n."""
    import subprocess
    out = subprocess.run(["nm", "-n", elf_path], capture_output=True, text=True, check=True).stdout
    syms = []
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[0] != "U" and all(c in "0123456789abcdefABCDEF" for c in parts[0]):
            syms.append((int(parts[0], 16), parts[2]))
    return syms


def report(rom, ranges, target, elf_path, out_path, top=40):
    """Per matched target window: ROM offset and range, 3dsx offset, ELF section and symbol. Groups by symbol."""
    count, distinct, skipped, nw, offs, matched = scan_full(rom, ranges, target)
    with open(elf_path, "rb") as f:
        elf = f.read()
    secs = elf_sections(elf_path)
    syms = elf_symbols(elf_path)
    import bisect
    addrs = [a for a, _ in syms]
    # ELF copies of each matched window: file offset -> (section, vaddr, symbol)
    where = {}
    for w in matched:
        hits = []
        pos = elf.find(w)
        while pos >= 0 and len(hits) < 8:
            sec = next((n for n, off, size, va in secs if off <= pos < off + size), "(none)")
            va = next((va + (pos - off) for n, off, size, va in secs if off <= pos < off + size), 0)
            k = bisect.bisect_right(addrs, va) - 1
            sym = "%s+%x" % (syms[k][1], va - syms[k][0]) if k >= 0 else "(none)"
            hits.append((pos, sec, va, sym))
            pos = elf.find(w, pos + 1)
        where[w] = hits
    groups = {}
    lines = []
    for i in offs:
        w = bytes(target[i:i + WIN])
        rom_off, lab = matched[w]
        hits = where.get(w) or [(-1, "(not in the ELF as raw bytes)", 0, "(none)")]
        pos, sec, va, sym = hits[0]
        name = sym.split("+")[0]
        lines.append("rom %06x %s  3dsx %08x  elf %08x %s %08x %s" % (rom_off, lab, i, pos, sec, va, sym))
        groups.setdefault((name, sec, lab), []).append(i)
    with open(out_path, "w") as f:
        f.write("\n".join(lines) + "\n")
    rows = []
    for key, glist in groups.items():
        # bytes covered: the union of the 64-byte windows of this group in the file
        glist.sort()
        cov = 0
        end = -1
        for g in glist:
            a = max(g, end)
            b = g + WIN
            if b > a:
                cov += b - a
                end = b
        rows.append((len(glist), cov, key))
    rows.sort(reverse=True)
    print("rom_report: %s windows %d (distinct %d), groups %d, written %s" % (elf_path, count, distinct, len(rows), out_path))
    for n, cov, (name, sec, lab) in rows[:top]:
        print("  %6d windows %8d bytes  %-40s %-10s %s" % (n, cov, name[:40], sec, lab))
    return count


def selftest():
    bad = 0
    rng = random.Random(11)
    rom = bytearray(rng.randbytes(0x4000))
    ranges = [(0x1000, 0x800), (0x2800, 0x400)]
    # clean target: seeded random bytes, no window of the ROM ranges: 0
    clean = bytearray(rng.randbytes(0x3000))
    c, d, sk, nw = scan(bytes(rom), ranges, bytes(clean))
    if c != 0 or d != 0:
        print("FAIL rom_scan selftest: clean target counted %d windows" % c); bad += 1
    # seeded copy: one 64-byte window of the ROM asset range is placed in the target: found
    seeded = bytearray(clean)
    seeded[0x0900:0x0900 + WIN] = rom[0x1100:0x1100 + WIN]
    c, d, sk, nw = scan(bytes(rom), ranges, bytes(seeded))
    if c < 1 or d < 1:
        print("FAIL rom_scan selftest: seeded 64-byte asset window not found (count %d)" % c); bad += 1
    # a second copy of the same window: 2 offsets in the target
    seeded2 = bytearray(seeded)
    seeded2[0x2000:0x2000 + WIN] = rom[0x1100:0x1100 + WIN]
    c2, d2, _sk, _nw = scan(bytes(rom), ranges, bytes(seeded2))
    if c2 != c + 1 or d2 != d:
        print("FAIL rom_scan selftest: second copy counted %d, want %d" % (c2, c + 1)); bad += 1
    # constant windows: zero padding in the ROM range and in the target is skipped, not counted
    rom0 = bytearray(rom)
    rom0[0x2800:0x2800 + 0x100] = bytes(0x100)
    tgt0 = bytes(0x800)
    c0, d0, sk0, _nw0 = scan(bytes(rom0), [(0x2800, 0x100)], tgt0)
    if c0 != 0 or sk0 == 0:
        print("FAIL rom_scan selftest: zero padding counted (%d) or not skipped (%d)" % (c0, sk0)); bad += 1
    # a range outside the ROM is refused
    try:
        scan(bytes(rom), [(0x3F00, 0x200)], bytes(clean))
        print("FAIL rom_scan selftest: range past the ROM end accepted"); bad += 1
    except ValueError:
        pass
    print("rom_scan selftest: windows %d, seeded count %d, second copy %d, bad %d" % (nw, c, c2, bad))
    return 1 if bad else 0


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", default=ROM_DEFAULT)
    ap.add_argument("--root", default=".")
    ap.add_argument("--max", type=int, default=0, help="largest allowed count per file (gate: 0)")
    ap.add_argument("--selftest", action="store_true")
    ap.add_argument("--report", action="store_true", help="per match: ROM offset, 3dsx offset, ELF section and symbol; groups by symbol")
    ap.add_argument("--elf", default="", help="the .elf of the build (report mode)")
    ap.add_argument("--out", default="", help="report lines file (report mode)")
    ap.add_argument("files", nargs="*")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    if not a.files:
        print("rom_scan: give at least one build file", file=sys.stderr)
        return 2
    with open(a.rom, "rb") as f:
        rom = f.read()
    ranges = asset_ranges(a.root)
    if a.report:
        if not a.elf or not a.out or len(a.files) != 1:
            print("rom_scan: --report needs --elf, --out and one file", file=sys.stderr)
            return 2
        with open(a.files[0], "rb") as f:
            target = f.read()
        report(rom, ranges, target, a.elf, a.out)
        return 0
    worst = 0
    for path in a.files:
        with open(path, "rb") as f:
            target = f.read()
        count, distinct, skipped, nw = scan(rom, ranges, target)
        print("rom_scan: %s windows %d distinct %d (asset windows %d, constant skipped %d, ranges %d)"
              % (path, count, distinct, nw, skipped, len(ranges)))
        worst = max(worst, count)
    return 1 if worst > a.max else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
