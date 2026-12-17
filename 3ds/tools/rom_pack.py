#!/usr/bin/env python3
"""S3 all-in-one: pack the pm_rom_keep ranges of the user's US ROM into one file (rom.pak, the romfs entry romfs:/rom.pak).

The layout is the one pm_os.c reads: segment k of 3ds/src/rom_remap.h (start, len, packed_off) holds ROM bytes
[start, start+len) at pak offset packed_off. The pak is PM_ROM_PACKED bytes. Its first 0x40 bytes are the ROM header.
The output is a build product: never commit it (it holds ROM bytes).

The ROM is checked before packing: size PM_ROM_FULL, big-endian magic 0x80371240, and the FNV-1a of the first
ROM_HEAD_BYTES bytes equal to ROM_HEAD_FNV (both from pm_os.c). The constants come from the source files, not from this text.

Usage (repo root or worktree):
  python3 3ds/tools/rom_pack.py [--rom ver/us/baserom.z64] [--out build3ds/out/rompak/rom.pak]
  python3 3ds/tools/rom_pack.py --selftest     (synthetic ROM in a temp folder; no ROM bytes are read or written to the repo)
"""
import argparse
import os
import random
import re
import sys
import tempfile

ROM_SIZE_DEFAULT = "ver/us/baserom.z64"
OUT_DEFAULT = "build3ds/out/rompak/rom.pak"
MAGIC = 0x80371240


def read_constants(root):
    """PM_ROM_FULL, PM_ROM_PACKED, the keep segments (rom_remap.h); ROM_HEAD_BYTES, ROM_HEAD_FNV (pm_os.c)."""
    with open(os.path.join(root, "3ds/src/rom_remap.h"), "r") as f:
        remap = f.read()
    full = int(re.search(r"#define PM_ROM_FULL (0x[0-9A-Fa-f]+)u?", remap).group(1), 16)
    packed = int(re.search(r"#define PM_ROM_PACKED (0x[0-9A-Fa-f]+)u?", remap).group(1), 16)
    segs = [(int(a, 16), int(b, 16), int(c, 16)) for a, b, c in
            re.findall(r"\{\s*(0x[0-9A-Fa-f]+),\s*(0x[0-9A-Fa-f]+),\s*(0x[0-9A-Fa-f]+)\s*\}", remap)]
    with open(os.path.join(root, "3ds/src/pm_os.c"), "r") as f:
        osrc = f.read()
    head_bytes = int(re.search(r"#define ROM_HEAD_BYTES (0x[0-9A-Fa-f]+)u?", osrc).group(1), 16)
    head_fnv = int(re.search(r"#define ROM_HEAD_FNV (0x[0-9A-Fa-f]+)u?", osrc).group(1), 16)
    return full, packed, segs, head_bytes, head_fnv


def fnv1a(data):
    """32 bit FNV-1a, the same hash as pm_os.c (h = (h ^ b) * 16777619)."""
    h = 2166136261
    for b in data:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


def check_segments(segs, full, packed):
    """The table must be packed back to back, inside the ROM, and sum to PM_ROM_PACKED."""
    off = 0
    for start, ln, po in segs:
        if po != off or start + ln > full or ln == 0:
            raise ValueError("keep table: segment start %08x len %x packed %08x does not follow" % (start, ln, po))
        off += ln
    if off != packed:
        raise ValueError("keep table sums to %08x, PM_ROM_PACKED is %08x" % (off, packed))


def pack(rom, full, packed, segs, head_bytes, head_fnv):
    """Return the pak bytes for a ROM image (bytes-like of PM_ROM_FULL bytes). Raises ValueError on a wrong ROM."""
    if len(rom) != full:
        raise ValueError("ROM size is %d bytes, expected %d" % (len(rom), full))
    if int.from_bytes(rom[0:4], "big") != MAGIC:
        raise ValueError("not a big-endian N64 ROM (magic %s)" % rom[0:4].hex())
    h = fnv1a(rom[:head_bytes])
    if h != head_fnv:
        raise ValueError("wrong ROM version (header check %08x, want %08x)" % (h, head_fnv))
    check_segments(segs, full, packed)
    return b"".join(bytes(rom[s:s + ln]) for s, ln, _ in segs)


def fill_rows(root):
    """(ROM offset, size, blob offset) of every row of 3ds/src/romfill_tab.c, and the blob size."""
    with open(os.path.join(root, "3ds/src/romfill_tab.c"), "r") as f:
        t = f.read()
    rows = [(int(a, 16), int(b), int(c)) for a, b, c in re.findall(r'\{ "[A-Za-z0-9_]+", 0x([0-9A-Fa-f]+)U, (\d+)U, \d, (\d+)U \}', t)]
    total = int(re.search(r"pm_romfill_blob_bytes = (\d+)U", t).group(1))
    return rows, total


def fill_blob(rom, rows, total):
    """The raw ROM bytes of every fill row back to back (lite rom.pak, after the packed image). Checked against the table."""
    parts = []
    pos = 0
    for off, size, blob in rows:
        if blob != pos or off + size > len(rom):
            raise ValueError("fill table: row at %06x size %d blob %d does not follow (expected blob %d)" % (off, size, blob, pos))
        parts.append(bytes(rom[off:off + size]))
        pos += size
    if pos != total:
        raise ValueError("fill table sums to %d, pm_romfill_blob_bytes is %d" % (pos, total))
    return b"".join(parts)


def verify(rom, pak, segs):
    """Return the indexes of the segments whose pak bytes differ from the ROM bytes (empty list: all equal)."""
    return [k for k, (s, ln, po) in enumerate(segs) if rom[s:s + ln] != pak[po:po + ln]]


def range_fnvs(rom, pak, segs):
    """(ROM FNV, pak FNV) per segment, the numbers the gate compares."""
    return [(fnv1a(rom[s:s + ln]), fnv1a(pak[po:po + ln])) for s, ln, po in segs]


def write_atomic(path, data):
    d = os.path.dirname(os.path.abspath(path))
    os.makedirs(d, exist_ok=True)
    fd, tmp = tempfile.mkstemp(dir=d, prefix=".rom_pak_")
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(data)
        os.replace(tmp, path)
    except BaseException:
        if os.path.exists(tmp):
            os.remove(tmp)
        raise


def selftest(root):
    full, packed, segs, head_bytes, head_fnv = read_constants(root)
    bad = 0
    rng = random.Random(7)
    # synthetic ROM: seeded bytes everywhere, header magic and a head that matches its own FNV (no ROM bytes used)
    rom = bytearray(rng.randbytes(full))
    rom[0:4] = MAGIC.to_bytes(4, "big")
    fake_fnv = fnv1a(rom[:head_bytes])
    try:
        pak = pack(rom, full, packed, segs, head_bytes, fake_fnv)
    except ValueError as e:
        print("FAIL rom_pack selftest: pack refused a good fake ROM: %s" % e)
        return 1
    if len(pak) != packed:
        print("FAIL rom_pack selftest: pak size %d, want %d" % (len(pak), packed)); bad += 1
    if verify(rom, pak, segs):
        print("FAIL rom_pack selftest: segments differ after pack"); bad += 1
    fnvs = range_fnvs(rom, pak, segs)
    if any(r != p for r, p in fnvs):
        print("FAIL rom_pack selftest: range FNV differs"); bad += 1
    # fault 1: one byte of pak flipped in segment 5 -> verify names segment 5
    k = 5
    s, ln, po = segs[k]
    corrupt = bytearray(pak)
    corrupt[po + ln // 2] ^= 0x01
    if verify(rom, bytes(corrupt), segs) != [k]:
        print("FAIL rom_pack selftest: flipped pak byte not found in segment %d" % k); bad += 1
    # fault 2: a changed ROM byte outside every kept range is not in the pak (verify stays empty)
    kept = set()
    for s2, ln2, _ in segs:
        kept.update(range(s2, s2 + ln2))
    outside = next(i for i in range(head_bytes, full) if i not in kept)
    rom2 = bytearray(rom)
    rom2[outside] ^= 0xFF
    if pack(rom2, full, packed, segs, head_bytes, fake_fnv) != pak:
        print("FAIL rom_pack selftest: a dropped byte changed the pak"); bad += 1
    # fault 3: a wrong head FNV and a wrong size are refused
    for name, args in (("head", (rom, full, packed, segs, head_bytes, fake_fnv ^ 1)),
                       ("size", (rom[:-1], full, packed, segs, head_bytes, fake_fnv))):
        try:
            pack(*args)
            print("FAIL rom_pack selftest: wrong %s accepted" % name); bad += 1
        except ValueError:
            pass
    # fault 4: a broken keep table (a gap) is refused
    try:
        check_segments([(0, 0x40, 0), (0x100, 0x40, 0x41)], full, packed)
        print("FAIL rom_pack selftest: gap in keep table accepted"); bad += 1
    except ValueError:
        pass
    # lite fill blob: seeded rows, the bytes equal the ROM bytes; a gap or a wrong total is refused
    frows = [(0x100, 32, 0), (0x400, 48, 32), (0x1000, 16, 80)]
    fb = fill_blob(rom, frows, 96)
    if fb != bytes(rom[0x100:0x120]) + bytes(rom[0x400:0x430]) + bytes(rom[0x1000:0x1010]):
        print("FAIL rom_pack selftest: fill blob bytes differ"); bad += 1
    for name, args in (("gap", (rom, [(0x100, 32, 0), (0x400, 48, 33)], 81)), ("total", (rom, frows, 97))):
        try:
            fill_blob(*args)
            print("FAIL rom_pack selftest: fill %s accepted" % name); bad += 1
        except ValueError:
            pass
    # the write path: the file holds the packed bytes and a rerun replaces it
    with tempfile.TemporaryDirectory() as tmp:
        p = os.path.join(tmp, "sub", "rom.pak")
        write_atomic(p, pak)
        write_atomic(p, pak)
        with open(p, "rb") as f:
            if f.read() != pak:
                print("FAIL rom_pack selftest: written pak differs"); bad += 1
        if os.listdir(os.path.dirname(p)) != ["rom.pak"]:
            print("FAIL rom_pack selftest: temp file left behind"); bad += 1
    eq = sum(1 for r, p in fnvs if r == p)
    print("rom_pack selftest: segments %d, range fnv equal %d, pak bytes %d, bad %d" % (len(segs), eq, len(pak), bad))
    return 1 if bad else 0


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", default=ROM_SIZE_DEFAULT)
    ap.add_argument("--out", default=OUT_DEFAULT)
    ap.add_argument("--root", default=".")
    ap.add_argument("--fill", action="store_true", help="lite pak: append the fill blob of 3ds/src/romfill_tab.c (PM_NOASSET build)")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest(a.root)
    full, packed, segs, head_bytes, head_fnv = read_constants(a.root)
    with open(a.rom, "rb") as f:
        rom = f.read()
    try:
        pak = pack(rom, full, packed, segs, head_bytes, head_fnv)
    except ValueError as e:
        print("rom_pack: refused %s: %s" % (a.rom, e), file=sys.stderr)
        return 1
    if verify(rom, pak, segs):
        print("rom_pack: verify failed", file=sys.stderr)
        return 1
    if a.fill:
        rows, total = fill_rows(a.root)
        try:
            pak = pak + fill_blob(rom, rows, total)
        except ValueError as e:
            print("rom_pack: %s" % e, file=sys.stderr)
            return 1
    write_atomic(a.out, pak)
    print("rom_pack: wrote %s, %d bytes, %d segments" % (a.out, len(pak), len(segs)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
