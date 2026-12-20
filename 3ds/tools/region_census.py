#!/usr/bin/env python3
"""region_census.py: read-only census of the version differences of the decomp (ws_REGION1).

Writes one text file. Writes no game file. Prints no ROM content.
  1. ROM identity: the constants the port checks (read from the code), the checksum.sha1 of each version, and the ROM
     files found under --rom-root by basename, with the version whose SHA1 they match.
  2. VERSION sites: every #if/#ifdef/#ifndef group that names VERSION_US, _JP, _PAL or _IQUE, and every other use,
     per source file and per class. Class (heuristic, read from the guarded lines):
       c  layout: struct, union, enum, typedef, an array declaration, a SIZE/COUNT/MAX define, #include
       b  code: a statement, a keyword (if, for, return...) or a call
       a  data: values, strings and initializer lists only
  3. Splat ROM rows of ver/us, ver/pal, ver/jp: asset rows (all splat types except code types) compared by
     (type, name, ordinal). The size of a row is the gap to the next listed ROM offset (GUESS: includes padding).
     The last listed row has no size.

Usage: python3 3ds/tools/region_census.py --root <repo or worktree> --out <file> [--rows-out <file>] [--rom-root <dir>]
"""
import argparse
import hashlib
import os
import re
import sys

SCAN = ['src', 'include', '3ds/src', '3ds/include']
VERS = ['US', 'JP', 'PAL', 'IQUE']
SPLAT_VERS = ['us', 'pal', 'jp']
VER_RE = re.compile(r'\bVERSION_(US|JP|PAL|IQUE)\b')
DIR_RE = re.compile(r'^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)$')
STR_RE = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'')
LINE_COM_RE = re.compile(r'//.*$')
BLOCK_COM_RE = re.compile(r'/\*.*?\*/', re.S)
LAYOUT_RE = re.compile(
    r'\b(struct|union|enum|typedef)\b'
    r'|^\s*#\s*include\b'
    r'|^\s*(?!return\b)(static\s+|const\s+|extern\s+|unsigned\s+|signed\s+)*[A-Za-z_][\w\s\*]*\s+\*?\w+\s*\[[^\]]*\]\s*(=|;)'
    r'|^\s*#\s*define\s+\w*(SIZE|COUNT|NUM|MAX|LEN|CAP)\w*\s+\(?\s*(0x[0-9A-Fa-f]+|\d+)')
CODE_RE = re.compile(r'\b(if|for|while|switch|return|do|goto|case)\b|;|\b[A-Za-z_]\w*\s*\(')
NUM_RE = re.compile(r'^(0x[0-9A-Fa-f]+|\d+)$')
ENT_RE = re.compile(r'^\s*-\s*\[\s*([^,\]]+?)\s*,\s*([^,\]\s]+)\s*(?:,\s*([^,\]]*?)\s*)?(?:[,\]]|#|$)')
NONASSET = {'c', 'hasm', 'asm', 'lib', '.data', '.rodata', '.bss', '.text', 'auto'}
HEX40 = re.compile(r'\b[0-9a-f]{40}\b')


def vers_in(s):
    return set(m.group(1) for m in VER_RE.finditer(s))


def clean(text):
    # keep line numbers: a block comment becomes the same count of newlines
    text = BLOCK_COM_RE.sub(lambda m: '\n' * m.group(0).count('\n'), text)
    return text


def classify(lines, rel):
    body = []
    for l in lines:
        l = STR_RE.sub('""', LINE_COM_RE.sub('', l))
        if l.strip() and not DIR_RE.match(l):
            body.append(l)
    if any(LAYOUT_RE.search(l) for l in body):
        return 'c'
    if any(CODE_RE.search(l) for l in body):
        return 'b'
    return 'a'


def scan_file(rel, text, sites, exprs):
    lines = clean(text).split('\n')
    stack = []  # [start line, set of versions]
    for i, line in enumerate(lines):
        m = DIR_RE.match(line)
        if m:
            kind, rest = m.group(1), m.group(2)
            if kind in ('if', 'ifdef', 'ifndef'):
                stack.append([i, vers_in(rest)])
            elif kind == 'elif' and stack:
                stack[-1][1] |= vers_in(rest)
            elif kind == 'endif' and stack:
                start, vs = stack.pop()
                if vs:
                    sites.append((rel, 'dir', vs, classify(lines[start:i + 1], rel)))
            continue
        vs = vers_in(STR_RE.sub('""', LINE_COM_RE.sub('', line)))
        if vs:
            exprs.append((rel, vs, classify([line], rel)))


def sources(root):
    out = []
    for d in SCAN:
        base = os.path.join(root, d)
        for dp, dn, fn in os.walk(base):
            for f in fn:
                if f.endswith(('.c', '.h', '.inc')):
                    out.append(os.path.relpath(os.path.join(dp, f), root).replace(os.sep, '/'))
    return sorted(out)


def read(path):
    with open(path, encoding='utf-8', errors='replace', newline=None) as f:
        return f.read()


def rom_consts(root):
    res = {}
    pm_os = os.path.join(root, '3ds/src/pm_os.c')
    remap = os.path.join(root, '3ds/src/rom_remap.h')
    if os.path.isfile(pm_os):
        t = read(pm_os)
        for name in ('ROM_HEAD_FNV', 'ROM_HEAD_BYTES'):
            m = re.search(r'#define\s+' + name + r'\s+(0x[0-9A-Fa-f]+)u?', t)
            res[name] = m.group(1) if m else 'not found'
        m = re.search(r'magic\s*!=\s*(0x[0-9A-Fa-f]+)u', t)
        res['z64 magic (pm_os.c)'] = m.group(1) if m else 'not found'
    if os.path.isfile(remap):
        t = read(remap)
        for name in ('PM_ROM_FULL', 'PM_ROM_PACKED'):
            m = re.search(r'#define\s+' + name + r'\s+(0x[0-9A-Fa-f]+)u?', t)
            res[name] = m.group(1) if m else 'not found'
    return res


def checksums(root):
    res = {}
    for v in ['us', 'pal', 'jp', 'ique']:
        p = os.path.join(root, 'ver', v, 'checksum.sha1')
        m = HEX40.search(read(p)) if os.path.isfile(p) else None
        res[v] = m.group(0) if m else None
    return res


def sha1_file(path):
    h = hashlib.sha1()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def find_roms(rom_root, sums):
    rows = []
    if not rom_root or not os.path.isdir(rom_root):
        return rows
    for dp, dn, fn in os.walk(rom_root):
        dn[:] = [d for d in dn if d != '.git']
        for f in fn:
            lf = f.lower()
            if not (lf.startswith('baserom') or lf.endswith(('.z64', '.n64', '.v64'))):
                continue
            p = os.path.join(dp, f)
            if not os.path.isfile(p) or os.path.getsize(p) < 0x100000:
                continue
            h = sha1_file(p)
            match = [v for v, s in sums.items() if s == h]
            rows.append((f, match[0] if match else 'none'))
    return rows


def splat_rows(path):
    if not os.path.isfile(path):
        return None
    ents = []
    for line in read(path).split('\n'):
        m = ENT_RE.match(line)
        if not m or not NUM_RE.match(m.group(1)):
            continue
        s = m.group(1)
        start = int(s, 16) if s.lower().startswith('0x') else int(s, 10)
        ents.append((start, m.group(2), (m.group(3) or '').strip()))
    ents.sort(key=lambda e: e[0])
    uniq = sorted(set(e[0] for e in ents))
    nxt = {}
    for i, s in enumerate(uniq):
        nxt[s] = uniq[i + 1] - s if i + 1 < len(uniq) else None
    rows = {}
    seen = {}
    for start, typ, name in ents:
        if typ in NONASSET:
            continue
        k = (typ, name)
        n = seen.get(k, 0)
        seen[k] = n + 1
        rows[(typ, name, n)] = (start, nxt[start])
    return rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--root', required=True)
    ap.add_argument('--out', required=True)
    ap.add_argument('--rows-out')
    ap.add_argument('--rom-root')
    a = ap.parse_args()
    root = os.path.abspath(a.root)
    out = []
    P = out.append

    # 1. ROM identity
    P('# region census (ws_REGION1). Read only. Printed: facts from the code and checksum files, ROM basenames, no ROM bytes.')
    P('## 1 ROM identity')
    for k, v in rom_consts(root).items():
        P('code ' + k + ' = ' + v)
    sums = checksums(root)
    for v, s in sums.items():
        P('checksum.sha1 ' + v + ' = ' + (s or 'missing'))
    P('fnv: FNV-1a 32 (pm_romfill.c:5-9), offset 2166136261, prime 16777619, over the first ROM_HEAD_BYTES bytes')
    roms = find_roms(a.rom_root, {v: s for v, s in sums.items() if s})
    P('rom files found under --rom-root (basename, SHA1 match): ' + str(len(roms)))
    for f, m in roms:
        P('rom ' + f + ' sha1-match ' + m)
    P('')

    # 2. VERSION sites
    sites, exprs = [], []
    files = sources(root)
    for rel in files:
        scan_file(rel, clean(read(os.path.join(root, rel))), sites, exprs)
    per = {}
    for rel, kind, vs, cls in sites:
        d = per.setdefault(rel, {'dir': 0, 'expr': 0, 'a': 0, 'b': 0, 'c': 0, 'US': 0, 'JP': 0, 'PAL': 0, 'IQUE': 0})
        d['dir'] += 1
        d[cls] += 1
        for v in vs:
            d[v] += 1
    for rel, vs, cls in exprs:
        d = per.setdefault(rel, {'dir': 0, 'expr': 0, 'a': 0, 'b': 0, 'c': 0, 'US': 0, 'JP': 0, 'PAL': 0, 'IQUE': 0})
        d['expr'] += 1
        d[cls] += 1
        for v in vs:
            d[v] += 1
    tot = {'dir': 0, 'expr': 0, 'a': 0, 'b': 0, 'c': 0}
    for d in per.values():
        for k in tot:
            tot[k] += d[k]
    P('## 2 VERSION sites (source files scanned: ' + str(len(files)) + ', ' + ', '.join(SCAN) + ')')
    P('sites: directive groups ' + str(tot['dir']) + ', other uses ' + str(tot['expr']))
    P('class of all sites: a data ' + str(tot['a']) + ', b code ' + str(tot['b']) + ', c layout ' + str(tot['c']))
    P('file | dir | expr | a | b | c | total | US | JP | PAL | IQUE')
    for rel in sorted(per, key=lambda r: (-(per[r]['dir'] + per[r]['expr']), r)):
        d = per[rel]
        total = d['dir'] + d['expr']
        P('%s | %d | %d | %d | %d | %d | %d | %d | %d | %d | %d' % (rel, d['dir'], d['expr'], d['a'], d['b'], d['c'], total,
                                                               d['US'], d['JP'], d['PAL'], d['IQUE']))
    P('')

    # 3. splat ROM rows
    P('## 3 splat ROM rows (asset rows, types not in ' + ','.join(sorted(NONASSET)) + ')')
    R = {}
    for v in SPLAT_VERS:
        R[v] = splat_rows(os.path.join(root, 'ver', v, 'splat.yaml'))
        P(v + ' splat.yaml rows: ' + ('missing' if R[v] is None else str(len(R[v]))))
    rowlines = []
    cats = {}
    bytype = {}
    present = [v for v in SPLAT_VERS if R[v] is not None]
    if present:
        keys = set()
        for v in present:
            keys |= set(R[v].keys())
        for k in sorted(keys, key=lambda x: (x[0], x[1], x[2])):
            have = [v for v in present if k in R[v]]
            if len(have) == len(present) and len(present) == 3:
                sizes = [R[v][k][1] for v in present]
                if None in sizes:
                    cat = 'all3 size unknown (last row)'
                elif len(set(sizes)) == 1:
                    cat = 'all3 same size'
                else:
                    cat = 'all3 size differs'
            elif len(have) == 1:
                cat = 'only ' + have[0]
            else:
                cat = 'in ' + '+'.join(have)
            cats[cat] = cats.get(cat, 0) + 1
            if cat.startswith('all3'):
                bytype.setdefault(k[0], {}).setdefault(cat, 0)
                bytype[k[0]][cat] += 1
            desc = []
            for v in SPLAT_VERS:
                if v in have:
                    s = R[v][k]
                    desc.append(v + ' 0x%X size %s' % (s[0], ('0x%X' % s[1]) if s[1] is not None else '-'))
                else:
                    desc.append(v + ' -')
            rowlines.append(k[0] + ' ' + k[1] + ' #' + str(k[2]) + ' | ' + cat + ' | ' + ' | '.join(desc))
    for cat in ['all3 same size', 'all3 size differs', 'all3 size unknown (last row)', 'in us+pal', 'in us+jp',
                'in pal+jp', 'only us', 'only pal', 'only jp']:
        P('rows ' + cat + ': ' + str(cats.get(cat, 0)))
    P('per type, all3 rows:')
    for t in sorted(bytype):
        P('  ' + t + ': ' + ', '.join('%s %d' % (c, n) for c, n in sorted(bytype[t].items())))
    P('')
    if a.rows_out:
        with open(a.rows_out, 'w', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(rowlines) + '\n')
        P('row list: ' + a.rows_out)

    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    with open(a.out, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(out) + '\n')
    print('region_census: wrote ' + a.out + ' (' + str(len(files)) + ' files, ' + str(len(sites) + len(exprs)) + ' sites)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
