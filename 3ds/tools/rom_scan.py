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


NZ_MIN = 16  # a window with fewer nonzero bytes is a chance hit (sparse data), ignored and counted


def nonzero(w):
    return sum(1 for x in w if x)


def map_inputs(map_path):
    """Sorted (vaddr, size, object) of every input section of the link map (the object is the .o path)."""
    import re
    import bisect  # noqa: F401
    with open(map_path, "r", errors="replace") as f:
        text = f.read()
    rows = []
    for m in re.finditer(r"^ (\.\S+)\s*\n?\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+\.o)\s*$", text, re.M):
        a, sz = int(m.group(2), 16), int(m.group(3), 16)
        if sz:
            rows.append((a, sz, m.group(4)))
    rows.sort()
    return rows


def committed_files(root):
    """The set of files git tracks (repo-relative, forward slashes)."""
    import subprocess
    out = subprocess.run(["git", "-C", root, "ls-files"], capture_output=True, text=True, check=True).stdout
    return set(out.split("\n"))


ALLOWED_DIRS = ("src/", "3ds/src/", "include/")
OBJ_PREFIX = "CMakeFiles/pm_3ds.dir/src/"


def source_of(obj, committed):
    """The committed source file of an object: stem + .c under src/, 3ds/src/ (the object path of the CMake build).
    None when no committed file matches (generated, build folder, library)."""
    if not obj.startswith(OBJ_PREFIX) or not obj.endswith(".o"):
        return None
    stem = obj[len(OBJ_PREFIX):-2]
    for cand in (stem + ".c", "3ds/src/" + stem + ".c"):
        if cand in committed:
            return cand
    return None


def decide(nz, obj, committed):
    """Class of one matched window: 'ignored' (chance hit), 'allowed_source' (its ELF symbol is in a committed source
    object), or 'unattributed' (a FAIL). obj is the input-section object of the ELF copy, None when there is no copy."""
    if nz < NZ_MIN:
        return "ignored"
    if obj is None:
        return "unattributed"
    return "allowed_source" if source_of(obj, committed) else "unattributed"


def gate_scan(rom, ranges, target, elf_path, map_path, committed, out_path, top=40):
    """The gate of S9. Classes of the target offsets whose window is in the ROM asset ranges:
    ignored (fewer than NZ_MIN nonzero bytes), allowed_source (the ELF symbol's object is a committed src/, 3ds/src/ or include/
    source), unattributed (no ELF copy, no object, or an object whose source is not committed: a FAIL).
    Returns (counts dict, unattributed list of (offset, reason))."""
    import bisect
    count, distinct, skipped, nw, offs, matched = scan_full(rom, ranges, target)
    with open(elf_path, "rb") as f:
        elf = f.read()
    minfo = map_inputs(map_path)
    starts = [a for a, _s, _o in minfo]
    where = {}
    for w in matched:
        pos = elf.find(w)
        where[w] = pos
    counts = {"ignored": 0, "allowed_source": 0, "unattributed": 0}
    groups = {}
    fails = []
    for i in offs:
        w = bytes(target[i:i + WIN])
        pos = where.get(w, -1)
        obj = None
        if pos >= 0:
            va = elf_vaddr(elf_path, pos)
            k = bisect.bisect_right(starts, va) - 1
            if k >= 0 and va < minfo[k][0] + minfo[k][1]:
                obj = minfo[k][2]
        cls = decide(nonzero(w), obj, committed)
        counts[cls] += 1
        if cls == "unattributed":
            why = "no ELF copy" if pos < 0 else ("no input section" if obj is None else "no committed source for %s" % obj)
            if nonzero(w) >= NZ_MIN:
                fails.append((i, why))
        elif cls == "allowed_source":
            src = source_of(obj, committed)
            groups[src] = groups.get(src, 0) + 1
    with open(out_path, "w") as f:
        for i, why in fails:
            f.write("3dsx %08x %s\n" % (i, why))
    print("rom_gate: %s ignored %d (nonzero < %d), allowed_source %d, unattributed %d (distinct %d, windows %d)"
          % (elf_path, counts["ignored"], NZ_MIN, counts["allowed_source"], counts["unattributed"], distinct, count))
    for src, n in sorted(groups.items(), key=lambda t: -t[1])[:top]:
        print("  allowed %6d  %s" % (n, src))
    return counts, fails


CODE_BASE = 0x100000  # makerom code.bin: byte j is the ELF load image at vaddr CODE_BASE + j (text at 0x100000, rodata, data follow)


def gate_code_bin(rom, ranges, target, map_path, committed, out_path, top=40):
    """The gate for makerom's uncompressed code.bin (the .code the CIA holds, decompressed). Byte j is vaddr CODE_BASE + j,
    so the symbol comes from the link map with no ELF search. Same classes as gate_scan."""
    import bisect
    count, distinct, skipped, nw, offs, matched = scan_full(rom, ranges, target)
    minfo = map_inputs(map_path)
    starts = [a for a, _s, _o in minfo]
    counts = {"ignored": 0, "allowed_source": 0, "unattributed": 0}
    groups = {}
    fails = []
    for i in offs:
        w = bytes(target[i:i + WIN])
        va = CODE_BASE + i
        k = bisect.bisect_right(starts, va) - 1
        obj = minfo[k][2] if k >= 0 and va < minfo[k][0] + minfo[k][1] else None
        cls = decide(nonzero(w), obj, committed)
        counts[cls] += 1
        if cls == "unattributed" and nonzero(w) >= NZ_MIN:
            fails.append((i, "no input section" if obj is None else "no committed source for %s" % obj))
        elif cls == "allowed_source":
            src = source_of(obj, committed)
            groups[src] = groups.get(src, 0) + 1
    with open(out_path, "w") as f:
        for i, why in fails:
            f.write("code.bin %08x %s\n" % (i, why))
    print("rom_gate_code: ignored %d (nonzero < %d), allowed_source %d, unattributed %d (distinct %d, windows %d)"
          % (counts["ignored"], NZ_MIN, counts["allowed_source"], counts["unattributed"], distinct, count))
    for src, n in sorted(groups.items(), key=lambda t: -t[1])[:top]:
        print("  allowed %6d  %s" % (n, src))
    return counts, fails


def elf_vaddr(elf_path, pos):
    """Virtual address of an ELF file offset (readelf section table)."""
    for name, off, size, va in _SECS.get(elf_path, []):
        if off <= pos < off + size:
            return va + (pos - off)
    if elf_path not in _SECS:
        _SECS[elf_path] = elf_sections(elf_path)
        return elf_vaddr(elf_path, pos)
    return -1


_SECS = {}


def gate_selftest():
    """Gate rules on seeded inputs: a window copied into a non-source object fails; one in a committed source object
    passes; a window with 10 nonzero bytes is ignored; the link map parses both line layouts."""
    import tempfile
    bad = 0
    committed = {"src/world/x/y.c", "3ds/src/pm_ok.c", "include/z.h"}
    w64 = 64
    if decide(w64, "CMakeFiles/pm_3ds.dir/src/nd_gen_tab.o", committed) != "unattributed":
        print("FAIL rom_scan gate selftest: window in a non-committed object passed"); bad += 1
    if decide(w64, None, committed) != "unattributed":
        print("FAIL rom_scan gate selftest: window with no symbol passed"); bad += 1
    if decide(w64, "CMakeFiles/pm_3ds.dir/src/src/world/x/y.o", committed) != "allowed_source":
        print("FAIL rom_scan gate selftest: window in a committed src object failed"); bad += 1
    if decide(w64, "CMakeFiles/pm_3ds.dir/src/pm_ok.o", committed) != "allowed_source":
        print("FAIL rom_scan gate selftest: window in a committed 3ds/src object failed"); bad += 1
    if decide(10, None, committed) != "ignored" or decide(15, "CMakeFiles/pm_3ds.dir/src/nd_gen_tab.o", committed) != "ignored":
        print("FAIL rom_scan gate selftest: a window below 16 nonzero bytes not ignored"); bad += 1
    if decide(16, None, committed) != "unattributed":
        print("FAIL rom_scan gate selftest: 16 nonzero bytes with no symbol not a fail"); bad += 1
    if source_of("CMakeFiles/pm_3ds.dir/src/src/world/x/y.o", committed | {"src/world/x/y.c"}) != "src/world/x/y.c":
        print("FAIL rom_scan gate selftest: source_of"); bad += 1
    txt = (" .data.a          0x00100000      0x40 CMakeFiles/pm_3ds.dir/src/src/world/x/y.o\n"
           " .rodata.long_name_here\n"
           "                0x00200000      0x80 CMakeFiles/pm_3ds.dir/src/nd_gen_tab.o\n"
           " .text.none    0x00300000      0x0 CMakeFiles/pm_3ds.dir/src/zero.o\n")
    with tempfile.TemporaryDirectory() as tmp:
        mp = os.path.join(tmp, "m.map")
        with open(mp, "w") as f:
            f.write(txt)
        rows = map_inputs(mp)
    if [(a, n, o.split("/")[-1]) for a, n, o in rows] != [(0x100000, 0x40, "y.o"), (0x200000, 0x80, "nd_gen_tab.o")]:
        print("FAIL rom_scan gate selftest: map parse %s" % (rows,)); bad += 1
    return bad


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
    bad += gate_selftest()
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
    ap.add_argument("--gate", action="store_true", help="S9 gate: unattributed matches fail (exit 1)")
    ap.add_argument("--map", default="", help="the link map of the build (gate mode)")
    ap.add_argument("--code-bin", action="store_true", help="gate mode: the file is makerom's decompressed code.bin")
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
    if a.gate and a.code_bin:
        if not a.map or not a.out or len(a.files) != 1:
            print("rom_scan: --gate --code-bin needs --map, --out and one file", file=sys.stderr)
            return 2
        with open(a.files[0], "rb") as f:
            target = f.read()
        counts, fails = gate_code_bin(rom, ranges, target, a.map, committed_files(a.root), a.out)
        return 0 if counts["unattributed"] == 0 else 1
    if a.gate:
        if not a.elf or not a.map or not a.out or len(a.files) != 1:
            print("rom_scan: --gate needs --elf, --map, --out and one file", file=sys.stderr)
            return 2
        with open(a.files[0], "rb") as f:
            target = f.read()
        counts, fails = gate_scan(rom, ranges, target, a.elf, a.map, committed_files(a.root), a.out)
        return 0 if counts["unattributed"] == 0 else 1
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
