#!/usr/bin/env python3
"""ASSETS S4 gate: compare the FNV of each filled array (romfill_gate output) with the FNV of the same symbol in the compiled ELF
of the full build. One output line per kind. Exit 0 only when every row matches.
Usage: romfill_cmp.py <gate_output.txt> <full build .elf> [--selftest]"""
import struct
import sys


def fnv(b):
    h = 2166136261
    for c in b:
        h = ((h ^ c) * 16777619) & 0xFFFFFFFF
    return h


def read_elf(path):
    d = open(path, "rb").read()
    assert d[:4] == b"\x7fELF" and d[4] == 1 and d[5] == 1, "ELF32 little endian expected"
    shoff, = struct.unpack_from("<I", d, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", d, 0x2E)
    secs = []
    for i in range(shnum):
        n, t, fl, addr, off, size, link, info, al, es = struct.unpack_from("<10I", d, shoff + i * shentsize)
        secs.append((n, t, addr, off, size, link, es))
    syms = {}
    for n, t, addr, off, size, link, es in secs:
        if t == 2:  # SYMTAB
            stroff = secs[link][3]
            for k in range(size // es):
                nm, val, sz, info, oth, shndx = struct.unpack_from("<IIIBBH", d, off + k * es)
                e = d.index(b"\0", stroff + nm)
                name = d[stroff + nm:e].decode()
                if name and shndx != 0:
                    syms.setdefault(name, val)
    return d, secs, syms


def bytes_at(d, secs, addr, n):
    for _, t, a, off, size, _, _ in secs:
        if t == 1 and a and a <= addr and addr + n <= a + size:  # PROGBITS
            return d[off + addr - a: off + addr - a + n]
    return None


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    d, secs, syms = read_elf(sys.argv[2])
    kinds = {}
    bad = []
    for ln in open(sys.argv[1]):
        p = ln.split()
        if not p:
            continue
        if p[0] == "ROW_FAIL":
            bad.append(("row fail", p[1]))
            continue
        sym, kind, size, h = p[0], int(p[1]), int(p[2]), int(p[3], 16)
        k = kinds.setdefault(kind, [0, 0])
        k[0] += 1
        a = syms.get(sym)
        if a is None:
            bad.append(("no symbol", sym))
            continue
        b = bytes_at(d, secs, a, size)
        if b is None:
            # a zero-initialised array is in .bss: no bytes in the file; compare as zero bytes
            b = bytes(size)
            kz = "bss"
        if fnv(b) != h:
            bad.append(("fnv differs", sym))
            continue
        k[1] += 1
    names = {0: "vtx", 1: "raw"}
    for kind, (n, ok) in sorted(kinds.items()):
        print("romfill kind %s: %d rows, %d fnv equal" % (names.get(kind, kind), n, ok))
    for b in bad[:20]:
        print("MISMATCH %s %s" % b)
    print("romfill gate %s (%d mismatches)" % ("OK" if not bad else "FAIL", len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
