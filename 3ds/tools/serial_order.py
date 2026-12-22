#!/usr/bin/env python3
# serial_order.py: a spawn serial store (X->serial = pm_interp_serial();) must follow the bare assignment of X (X = ...), within the
# earlier in the same function (from the function's first line to the store), or a parameter of the function. A store before the assignment writes through the old value of X (CRASH1: load_partner_actor wrote
# partnerActor->serial before partnerActor = battleStatus->partnerActor; the local was NULL, the store faulted on 0x444).
# Usage: serial_order.py <file-or-dir>... Prints one line per bad site and "serial_order sites N bad M". Exit 1 when bad > 0.
import os, re, sys

STORE = re.compile(r'\b(\w+)->serial\s*=\s*pm_interp_serial\(\)')

def bad_sites(path):
    with open(path, 'rb') as f:
        lines = f.read().decode('latin-1').splitlines()
    out = []
    n = 0
    for i, line in enumerate(lines):
        m = STORE.search(line)
        if not m:
            continue
        n += 1
        x = m.group(1)
        bare = re.compile(r'(?<![>.\w])' + re.escape(x) + r'\s*=(?!=)')
        # the function: back to its opening line (a line that starts at column 0 with a type or name, not a brace or a space)
        j = i
        while j > 0 and not re.match(r'[A-Za-z_]', lines[j]):
            j -= 1
        window = lines[j:i + 1]
        param = re.compile(r'(?<![>.\w])' + re.escape(x) + r'\b')
        if not any(bare.search(w) for w in window) and not param.search(lines[j]):
            out.append((i + 1, line.strip()))
    return n, out

def files(args):
    for a in args:
        if os.path.isdir(a):
            for root, _, names in os.walk(a):
                for nm in sorted(names):
                    if nm.endswith('.c') or nm.endswith('.h'):
                        yield os.path.join(root, nm)
        else:
            yield a

def main(argv):
    if not argv:
        print('usage: serial_order.py <file-or-dir>...', file=sys.stderr)
        return 2
    sites = 0
    bad = 0
    for p in files(argv):
        n, out = bad_sites(p)
        sites += n
        for ln, text in out:
            bad += 1
            print('serial_order BAD %s:%d %s' % (p, ln, text))
    print('serial_order sites %d bad %d' % (sites, bad))
    return 1 if bad else 0

if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
