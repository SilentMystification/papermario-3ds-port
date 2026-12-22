"""fi_balance: every FI_OPEN closes on every exit path of its block (FLKRX8b).

Usage:
  python3 3ds/tools/fi_balance.py              scan src/ and 3ds/src/ for FI_OPEN spans; exit 0 when all balance
  python3 3ds/tools/fi_balance.py --selftest   a balanced fixture passes, a fixture with a bare continue or an
                                               unclosed FI_OPEN must be flagged; exit 0 or 1

Rules, per FI_OPEN line:
  1. walk forward from it; the first FI_CLOSE at the same block depth ends the span.
  2. a break, continue or return at that depth (not inside a nested loop or switch of the span) needs an FI_CLOSE line
     directly before it.
  3. a '}' that ends the block before FI_CLOSE is an unclosed span.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
TOK = re.compile(r'\b(switch|for|while|do|if|else)\b|[{}]|\b(break|continue|return)\b|\bFI_OPEN\b|\bFI_CLOSE\b')


def clean(s):
    s = re.sub(r'"(\\.|[^"\\])*"', '""', s)
    s = re.sub(r"'(\\.|[^'\\])'", "''", s)
    s = re.sub(r'//.*', '', s)
    s = re.sub(r'/\*.*?\*/', '', s)
    return s


LABEL = re.compile(r'FI_OPEN\("(?:[a-z0-9_]+_(?:loop|part)_\d+|credits_(?:line|glyph))"')


def check(lines):
    """Returns a list of (line, message). Checked: the per-loop spans (label *_loop_N, *_part_N, credits_line, credits_glyph).
    The other FI_OPEN calls span functions (anchors, the message scope) and are not checked here."""
    bad = []
    for p, raw in enumerate(lines):
        if LABEL.search(raw) and not clean(raw).lstrip().startswith('*'):
            bad += [(p + 1, m) for m in walk(lines, p)]
    return bad


def walk(lines, p):
    """Violations of the span that starts at the FI_OPEN line p (0-based)."""
    stack = []  # kinds of nested blocks inside the span
    pending = None
    out = []
    prev = ''
    for j in range(p + 1, len(lines)):
        s = clean(lines[j])
        for m in TOK.finditer(s):
            t = m.group(0)
            if t == '{':
                stack.append(pending or 'other')
                pending = None
            elif t == '}':
                if not stack:
                    out.append('unclosed: block ends at line %d before FI_CLOSE' % (j + 1))
                    return out
                stack.pop()
            elif t in ('switch', 'for', 'while', 'do'):
                pending = t
            elif t == 'FI_CLOSE':
                if not stack:
                    return out
            elif t in ('break', 'continue', 'return'):
                if t == 'break' and any(k in ('switch', 'for', 'while', 'do') for k in stack):
                    continue
                if t == 'continue' and any(k in ('for', 'while', 'do') for k in stack):
                    continue
                if 'FI_CLOSE' not in prev:
                    out.append('line %d: %s without FI_CLOSE before it' % (j + 1, t))
        if s.strip():
            prev = s
    out.append('unclosed: FI_OPEN at line %d has no FI_CLOSE' % (p + 1))
    return out


def strip_comments(text):
    """Block comments become blank lines (same line count), so a comment never holds a checked FI_OPEN."""
    return re.sub(r'/\*.*?\*/', lambda m: '\n' * m.group(0).count('\n'), text, flags=re.S)


def scan():
    files = sorted(list((ROOT / 'src').rglob('*.c')) + list((ROOT / '3ds' / 'src').rglob('*.c')))
    n = 0
    fails = []
    for f in files:
        text = strip_comments(f.read_text(encoding='latin-1'))
        if 'FI_OPEN' not in text:
            continue
        n += 1
        for ln, msg in check(text.split('\n')):
            fails.append('%s:%d %s' % (f.relative_to(ROOT), ln, msg))
    for x in fails:
        print('FAIL', x)
    print('fi_balance: %d files, %d violations' % (n, len(fails)))
    return 1 if fails else 0


GOOD = """void f(void) {
    for (i = 0; i < n; i++) {
        FI_OPEN("a_loop_1", i);
        if (x) {
            FI_CLOSE();
            continue;
        }
        switch (k) { case 0: break; }
        FI_CLOSE();
    }
}"""
BAD_CONTINUE = """void f(void) {
    for (i = 0; i < n; i++) {
        FI_OPEN("a_loop_1", i);
        if (x) {
            continue;
        }
        FI_CLOSE();
    }
}"""
BAD_UNCLOSED = """void f(void) {
    for (i = 0; i < n; i++) {
        FI_OPEN("a_loop_1", i);
        draw();
    }
}"""


def selftest():
    ok = check(strip_comments(GOOD).split('\n')) == []
    flag1 = check(strip_comments(BAD_CONTINUE).split('\n')) != []
    flag2 = check(strip_comments(BAD_UNCLOSED).split('\n')) != []
    print('fi_balance selftest: good %s, bare continue flagged %s, unclosed flagged %s' % (ok, flag1, flag2))
    return 0 if (ok and flag1 and flag2) else 1


if __name__ == '__main__':
    if '--selftest' in sys.argv:
        sys.exit(selftest())
    sys.exit(scan())
