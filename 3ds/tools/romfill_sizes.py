#!/usr/bin/env python3
"""ASSETS S4 gate: every romfill row has the same size in the lite ELF as in the full ELF. Size = nm -S size when the symbol has one
(vtx arrays), else the distance to the next symbol by address (INCLUDE_IMG / INCLUDE_PAL binaries). A zero-init stub sits in .bss, so only
the size is compared, not the address. Usage: romfill_sizes.py <romfill_tab.c> <full.elf> <lite.elf>"""
import re, subprocess, sys

def syms(elf):
    out = subprocess.run(["nm", "-S", "-n", elf], capture_output=True, text=True, check=True).stdout.split("\n")
    L = []
    for ln in out:
        p = ln.split()
        if len(p) == 4: L.append((int(p[0], 16), int(p[1], 16), p[3]))
        elif len(p) == 3: L.append((int(p[0], 16), None, p[2]))
    return L

def sizes(elf, names):
    L = syms(elf)
    res = {}
    for i, (a, s, n) in enumerate(L):
        if n in names:
            if s is None:
                j = i + 1
                while j < len(L) and L[j][0] == a: j += 1
                s = L[j][0] - a if j < len(L) else None
            res[n] = s
    return res

names = re.findall(r'\{ "([A-Za-z0-9_]+)", 0x', open(sys.argv[1]).read())
f, l = sizes(sys.argv[2], set(names)), sizes(sys.argv[3], set(names))
bad = [n for n in names if n not in l or n not in f or f[n] != l[n]]
print("romfill sizes: %d rows, %d same size in full and lite ELF, %d differ" % (len(names), len(names) - len(bad), len(bad)))
for n in bad[:15]: print("DIFF", n, f.get(n), l.get(n))
sys.exit(1 if bad else 0)
