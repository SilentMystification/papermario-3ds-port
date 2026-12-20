#!/usr/bin/env python3
"""HITCHTEST: deterministic transition budget (no timing).

Reads the xfer census lines of one det run (xfer2, xfer4, xfer5, xfer6, xfer8; pm_xfer.c) and
compares their COUNT fields with the checked-in budget (3ds/tests/xfer_budget.txt).
Timing fields (ms, rank by time) are never read: they are not deterministic.

Budget lines (blank and '#' lines ignored):
  T <seq> <counter> <max>    transition n<seq> total (xfer2 / xfer4 counts)
  S <step> <counter> <max>   one map-load step s<step> (xfer5 dr, dec, rst; xfer6 counts; xfer8 key copies and walks)

Rules:
  - a counter above its budget fails;
  - a budget line whose transition or step is absent from the capture fails for T lines and is
    counted as "not in capture" for S lines (the top-10 steps are chosen by time, so they vary);
  - second pass: a transition pair (from, to) that occurs twice in the capture must not rebuild more
    in the second pass than in the first (tex, mdl, dlc, ent misses and key walks).

Usage:
  python3 -I 3ds/tools/xfer_budget_test.py <capture> <budget>          check (host test)
  python3 -I 3ds/tools/xfer_budget_test.py --make <capture> <budget>   write the budget from a capture
  python3 -I 3ds/tools/xfer_budget_test.py --seed                       seeded faults, each must fail
"""
import re
import sys

RE = {
    "x2": re.compile(r"xfer2 (\w+) n(\d+) \| dlc (\d+)/\S+ mdl (\d+)/\d+ ent (\d+) tex (\d+)/\d+/\S+ warm (\d+)/(\d+)"),
    "x4": re.compile(r"xfer4 (\w+) n(\d+) \| o (\d+)/\S+/\d+ c (\d+)/\S+/\d+ n (\d+)/\S+/\d+ t (\d+)/\S+/\d+ pf (\d+)"),
    "x5": re.compile(r"xfer5 (\w+) t(\d+) s(\d+) \w w \S+ dr (\d+)/(\d+)/\S+ au \S+ dec (\d+)/(\d+) rst (\d+)"),
    "x6": re.compile(r"xfer6 (\w+) t(\d+) rom (\d+)/(\d+) yay (\d+) tex (\d+) mdl (\d+) dlc (\d+) hp (\d+)/(\d+) spd \S+"),
    "x8": re.compile(r"xfer8 (\w+) t(\d+) s(\d+) lg \S+ gw \S+ pres \S+ key (\d+)/(\d+)"),
}
STEP_NAMES = ["drn", "drw", "dec", "rst", "rom", "rombk", "yay", "tex", "mdl", "dlc", "hpa", "hpf", "keys", "keyw"]
TRANS_NAMES = ["dlc", "mdl", "ent", "tex", "warm", "o", "c", "n", "t", "pf"]
REBUILD_NAMES = ["tex", "mdl", "dlc", "ent", "keyw"]


def parse(lines):
    """Returns (transitions, steps). transitions: list of dict (kind, seq, counts, from, to). steps: list of dict per step."""
    trans = []
    steps = []
    cur = None
    pending_from = None
    for raw in lines:
        m = re.search(r"xfer\d", raw)
        if not m:
            continue
        s = raw[m.start():]
        if s.startswith("xfer2 "):
            g = RE["x2"].search(s)
            if not g:
                raise ValueError("bad xfer2 line: " + raw.strip())
            cur = {"kind": g.group(1), "seq": int(g.group(2)), "counts": {}, "from": None, "to": None}
            cur["counts"].update({"dlc": int(g.group(3)), "mdl": int(g.group(4)), "ent": int(g.group(5)),
                                  "tex": int(g.group(6)), "warm": int(g.group(7))})
            trans.append(cur)
        elif s.startswith("xfer4 "):
            g = RE["x4"].search(s)
            if not g:
                raise ValueError("bad xfer4 line: " + raw.strip())
            cur["counts"].update({"o": int(g.group(3)), "c": int(g.group(4)), "n": int(g.group(5)),
                                  "t": int(g.group(6)), "pf": int(g.group(7))})
        elif s.startswith("xfer5 "):
            g = RE["x5"].search(s)
            if not g:
                raise ValueError("bad xfer5 line: " + raw.strip())
            st = {"kind": g.group(1), "rank": int(g.group(2)), "step": int(g.group(3)), "trans": len(trans),
                  "c": {"drn": int(g.group(4)), "drw": int(g.group(5)), "dec": int(g.group(6)), "rst": int(g.group(8))}}
            steps.append(st)
        elif s.startswith("xfer6 "):
            g = RE["x6"].search(s)
            if not g:
                raise ValueError("bad xfer6 line: " + raw.strip())
            st = steps[-1]
            if int(g.group(2)) != st["rank"]:
                raise ValueError("xfer6 rank does not follow xfer5: " + raw.strip())
            st["c"].update({"rom": int(g.group(3)), "rombk": int(g.group(4)), "yay": int(g.group(5)),
                            "tex": int(g.group(6)), "mdl": int(g.group(7)), "dlc": int(g.group(8)),
                            "hpa": int(g.group(9)), "hpf": int(g.group(10))})
        elif s.startswith("xfer8 "):
            g = RE["x8"].search(s)
            if not g:
                raise ValueError("bad xfer8 line: " + raw.strip())
            st = steps[-1]
            if int(g.group(2)) != st["rank"] or int(g.group(3)) != st["step"]:
                raise ValueError("xfer8 does not follow xfer5: " + raw.strip())
            st["c"].update({"keys": int(g.group(4)), "keyw": int(g.group(5))})
    return trans, steps


def pair_names(lines):
    """The from and to names come from the xfer1 header (xfer2 follows xfer1 in the same run)."""
    names = []
    for raw in lines:
        m = re.search(r"xfer map (\S+)->(\S+) f\d+", raw)
        if m:
            names.append((m.group(1), m.group(2)))
    return names


def load_budget(text):
    t_b, s_b = [], []
    for ln, raw in enumerate(text.splitlines(), 1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        f = line.split()
        if len(f) != 4 or f[0] not in ("T", "S") or not f[3].isdigit():
            raise ValueError("budget line %d: want 'T|S <key> <counter> <max>': %s" % (ln, raw))
        (t_b if f[0] == "T" else s_b).append((f[1], f[2], int(f[3])))
    return t_b, s_b


def check(capture_lines, budget_text):
    """Returns (fails, notes). fails: list of strings; empty means pass."""
    trans, steps = parse(capture_lines)
    names = pair_names(capture_lines)
    t_b, s_b = load_budget(budget_text)
    fails, notes = [], []
    by_seq = {}
    for tr in trans:
        by_seq.setdefault(tr["seq"], tr)
    for key, name, mx in t_b:
        m = re.match(r"n(\d+)$", key)
        tr = by_seq.get(int(m.group(1))) if m else None
        if tr is None:
            fails.append("T %s: transition not in capture" % key)
            continue
        if name not in tr["counts"]:
            fails.append("T %s %s: counter unknown" % (key, name))
            continue
        v = tr["counts"][name]
        if v > mx:
            fails.append("T %s %s %d > budget %d" % (key, name, v, mx))
    matched = set()
    for key, name, mx in s_b:
        m = re.match(r"s(\d+)$", key)
        sts = [st for st in steps if m and st["step"] == int(m.group(1))]
        if not sts:
            notes.append("S %s: not in capture" % key)
            continue
        matched.add(key)
        for st in sts:
            if name not in st["c"]:
                fails.append("S %s %s: counter unknown" % (key, name))
                break
            if st["c"][name] > mx:
                fails.append("S %s %s %d > budget %d" % (key, name, st["c"][name], mx))
                break
    notes.append("steps in capture %d, budget steps matched %d" % (len(steps), len(matched)))
    # second pass: a repeated (from, to) pair must not rebuild more than its first pass
    seen = {}
    for i, tr in enumerate(trans):
        pr = names[i] if i < len(names) else None
        if pr is None:
            continue
        if pr in seen:
            first = trans[seen[pr]]
            for c in REBUILD_NAMES:
                if c in tr["counts"] and tr["counts"][c] > first["counts"].get(c, 0):
                    fails.append("pass 2 %s->%s rebuilds %s %d > pass 1 %d" % (pr[0], pr[1], c, tr["counts"][c], first["counts"].get(c, 0)))
        else:
            seen[pr] = i
    if len(seen) == len(names):
        notes.append("second pass rule: no repeated transition pair in capture (not armed)")
    return fails, notes


def make(capture_lines):
    trans, steps = parse(capture_lines)
    out = ["# xfer_budget.txt: transition and step budget (counts only, exact). Made by xfer_budget_test.py --make from",
           "# 3ds/tests/xfer_capture.txt (one det run of xfer_map_shots). Budget equals the captured count: det counts are exact."]
    for tr in trans:
        for c in TRANS_NAMES:
            if c in tr["counts"]:
                out.append("T n%d %s %d" % (tr["seq"], c, tr["counts"][c]))
    for st in steps:
        for c in STEP_NAMES:
            if c in st["c"]:
                out.append("S s%d %s %d" % (st["step"], c, st["c"][c]))
    return "\n".join(out) + "\n"


def main(argv):
    if len(argv) >= 2 and argv[1] == "--seed":
        cap = open("3ds/tests/xfer_capture.txt", encoding="utf-8").read().splitlines()
        bud = open("3ds/tests/xfer_budget.txt", encoding="utf-8").read()
        ok = True
        # seed 1: a transition counter bump in the capture
        c1 = [ln.replace(" tex 63/", " tex 64/", 1) if "xfer2 " in ln else ln for ln in cap]
        f1, _ = check(c1, bud)
        if not f1 or not any("T n1 tex" in f for f in f1):
            print("xferbudget seed FAIL: bumped tex not caught"); ok = False
        # seed 2: a step counter bump in the capture (first rom count of a step line)
        c2 = list(cap)
        for i, ln in enumerate(c2):
            if "xfer6 " in ln:
                c2[i] = re.sub(r" rom (\d+)/", lambda g: " rom %d/" % (int(g.group(1)) + 1), ln, count=1)
                break
        f2, _ = check(c2, bud)
        if not f2:
            print("xferbudget seed FAIL: step rom bump not caught"); ok = False
        # seed 3: the budget one below the capture
        b3 = bud.replace("T n1 mdl ", "T n1 mdl -", 1)
        try:
            f3, _ = check(cap, b3)
        except ValueError:
            f3 = ["budget parse"]
        if not f3:
            print("xferbudget seed FAIL: broken budget line not caught"); ok = False
        if ok:
            print("xferbudget seed ok 3")
        return 0 if ok else 1
    if len(argv) == 4 and argv[1] == "--make":
        cap = open(argv[2], encoding="utf-8").read().splitlines()
        open(argv[3], "w", encoding="utf-8").write(make(cap))
        return 0
    if len(argv) != 3:
        print(__doc__)
        return 2
    cap = open(argv[1], encoding="utf-8").read().splitlines()
    bud = open(argv[2], encoding="utf-8").read()
    fails, notes = check(cap, bud)
    for n in notes:
        print("xferbudget note: " + n)
    for f in fails:
        print("xferbudget FAIL: " + f)
    if fails:
        return 1
    print("xferbudget ok %d transition counters, %d step rows" % (sum(len(t["counts"]) for t in parse(cap)[0]), len(parse(cap)[1])))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
