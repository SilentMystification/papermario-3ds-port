#!/usr/bin/env python3
"""ASSETS S4: lite stubs and the fill table for the ROM asset arrays (vtx arrays and INCLUDE_IMG / INCLUDE_PAL binaries).

Input: ver/us/splat.yaml (ROM offset of every asset), the C sources (which assets the game compiles), and the asset
root (assets/us and ver/us/build, ROM-made, only read for the array sizes). Output, no ROM byte anywhere:
  3ds/src/romfill_tab.c   {symbol, ROM offset, size, kind, offset of the row bytes in the rom.pak fill blob} (kind 0 = Vtx, swap16 of the first 12 bytes of each 16; 1 = raw copy)
  3ds/src/romfill_dst.c   the destination pointer of each table row (&symbol), linked only into the lite build
  <lite>/assets/us/<name>.vtx.inc.c   same declaration as the full file, empty initializer (zero bytes)
  <lite>/ver/us/build/<file>.bin       zero bytes, same size as the full .bin
Not covered (kind open, listed in the report): gfx arrays, *.inc.c data, headers, vtx_common (N() names).

Usage (repo root or worktree):
  python3 3ds/tools/romfill_gen.py [--root .] [--assets <main folder>] [--lite build3ds/out/lite] [--check]
  python3 3ds/tools/romfill_gen.py --selftest
"""
import argparse
import bisect
import os
import re
import sys
import tempfile

KIND_VTX = 0
KIND_RAW = 1
IMG_BPP4 = {"i4": 1, "ci4": 1, "ia4": 1}  # half a byte per pixel
IMG_BYTES = {"i8": 1, "ci8": 1, "ia8": 1, "ia16": 2, "rgba16": 2, "rgba32": 4}  # bytes per pixel
PAL_TYPES = ("palette",)


def img_size(t, w, h):
    if t in IMG_BPP4:
        return w * h // 2
    if t in IMG_BYTES:
        return w * h * IMG_BYTES[t]
    return None


def load_splat(path):
    import yaml
    with open(path, "r") as f:
        return yaml.load(f, Loader=getattr(yaml, "CSafeLoader", yaml.SafeLoader))


def flatten(Y, binsize, vtxsize):
    """List of (offset, type, path, w, h) for the image, palette and vtx entries, with the dir prefix of the parents.
    An 'auto' offset is the previous entry's offset plus its size (images from w*h, palettes and vtx from the real
    file). An entry after an entry of unknown size stays unresolved (offset None)."""
    out = []
    state = {"prev": None}  # (offset, size) of the previous entry in this list, size None = unknown

    def walk(lst, dr, start=None):
        prev = (start, 0) if isinstance(start, int) else None
        last_img = None
        for e in lst:
            if isinstance(e, list):
                off, typ = e[0], (e[1] if len(e) > 1 else None)
                name = str(e[2]) if len(e) > 2 else None
                w = e[3] if len(e) > 3 and isinstance(e[3], int) else None
                h = e[4] if len(e) > 4 and isinstance(e[4], int) else None
                sub = None
            else:
                off, typ, name = e.get("start"), e.get("type"), e.get("name")
                w = h = None
                sub = e.get("subsegments")
                d = e.get("dir")
            path = None
            if name is not None:
                path = os.path.normpath(os.path.join(dr, name)).replace("\\", "/")
            if off is None and not isinstance(e, list) and prev and prev[1] is not None:
                off = prev[0] + prev[1]
            if off == "auto":
                off = prev[0] + prev[1] if prev and prev[1] is not None else None
            if not isinstance(off, int):
                off = None
            size = None
            if typ in IMG_BPP4 or typ in IMG_BYTES:
                if w and h:
                    size = img_size(typ, w, h)
                last_img = typ
            elif typ in PAL_TYPES and path:
                size = binsize.get(path + ".pal")
                if size is None:
                    size = 32 if last_img in IMG_BPP4 else 512 if last_img else None
            elif typ == "vtx" and path:
                size = vtxsize.get(path)
            if typ in IMG_BPP4 or typ in IMG_BYTES or typ in PAL_TYPES or typ == "vtx":
                out.append((off, typ, path, w, h, size))
            prev = (off, size) if off is not None else None
            if sub:
                nd = dr
                if not isinstance(e, list) and e.get("dir"):
                    nd = os.path.join(dr, e["dir"])
                end = walk(sub, nd, off if isinstance(off, int) else None)
                prev = (end, 0) if end is not None else None
        return prev[0] + prev[1] if prev and prev[1] is not None else None

    walk(Y["segments"], "")
    return out


VTX_DECL = re.compile(r"^(?P<pre>(?:static\s+)?(?:const\s+)?Vtx(?:_t|_tn)?)\s+(?P<name>[A-Za-z_][A-Za-z0-9_]*)\[(?P<n>\d+)\]\s*=\s*\{\s*$")


def parse_vtx_file(text):
    """Return (header_lines, [(decl_prefix, name, n)]) of an assets/us .vtx.inc.c. Raises ValueError on a shape not handled."""
    hdr, decls = [], []
    for ln in text.split("\n"):
        m = VTX_DECL.match(ln)
        if m:
            decls.append((m.group("pre"), m.group("name"), int(m.group("n"))))
        elif ln.startswith("#include") or ln.startswith("#"):
            hdr.append(ln)
    if not decls:
        raise ValueError("no Vtx array")
    return hdr, decls


def vtx_stub(text):
    hdr, decls = parse_vtx_file(text)
    lines = list(hdr)
    for pre, name, n in decls:
        lines.append("%s %s[%d] = {};" % (pre, name, n))
    return "\n".join(lines) + "\n"


INC_RE = re.compile(r'^\s*#\s*include\s+"([^"]+\.vtx\.inc\.c)"')
IMG_RE = re.compile(r'^\s*INCLUDE_(IMG|PAL)\("([^"]+)",\s*([A-Za-z_][A-Za-z0-9_]*)\)')


PP_RE = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b\s*(.*?)\s*(?://.*|/\*.*)?$")
PP_COND = re.compile(r"^(!?)\s*(VERSION_[A-Z]+|0|1)$")


def pp_value(kind, arg):
    """True/False for '#if VERSION_X', '#if !VERSION_X', '#ifdef VERSION_X', '#if 0', '#if 1' (US build: only VERSION_US is 1),
    None for any other condition (taken as true)."""
    m = PP_COND.match(arg.replace("defined", "").strip())
    if not m:
        return None
    v = {"VERSION_US": True, "0": False, "1": True}.get(m.group(2), False)
    if kind == "ifndef":
        return not v
    return (not v) if m.group(1) else v


def live_lines(f):
    """Yield the lines of an open C file that are inside no inactive #if branch (version, 0/1 conditions only)."""
    stack = []  # (this branch active, any earlier branch taken, parent active)
    active = True
    for ln in f:
        m = PP_RE.match(ln)
        if m:
            kind, arg = m.group(1), m.group(2)
            if kind in ("if", "ifdef", "ifndef"):
                v = pp_value(kind, arg)
                v = True if v is None else v
                stack.append((active, v))
                active = active and v
                continue
            if kind == "elif" and stack:
                par, taken = stack[-1]
                v = pp_value("if", arg)
                v = True if v is None else v
                active = par and (not taken) and v
                stack[-1] = (par, taken or v)
                continue
            if kind == "else" and stack:
                par, taken = stack[-1]
                active = par and not taken
                stack[-1] = (par, True)
                continue
            if kind == "endif" and stack:
                active = stack.pop()[0]
                continue
        if active:
            yield ln


def scan_sources(root):
    """vtx includes (set of names) and incbin uses (file -> symbol) from src/ and 3ds/src/ (comments skipped)."""
    vtx, bins = set(), {}
    for sub in ("src", "3ds/src"):
        for dp, _, fs in os.walk(os.path.join(root, sub)):
            for fn in fs:
                if not fn.endswith((".c", ".h")):
                    continue
                with open(os.path.join(dp, fn), "r", errors="replace") as f:
                    for ln in live_lines(f):
                        m = INC_RE.match(ln)
                        if m:
                            vtx.add(m.group(1))
                            continue
                        m = IMG_RE.match(ln)
                        if m and m.group(3).endswith("_OFFSET"):
                            continue  # src/charset/charset.c: the 3ds build does not link it, the game reads these from the ROM by offset
                        if m:
                            bins.setdefault(m.group(2), m.group(3))
    return vtx, bins


def fmt_tab(rows):
    o = ["/* Generated by 3ds/tools/romfill_gen.py from ver/us/splat.yaml and the sources. Do not edit. No ROM byte is in this file. */",
         '#include "pm_romfill.h"', "const PmRomFillEnt pm_romfill_tab[] = {"]
    blob = 0
    for sym, off, size, kind in rows:
        o.append('    { "%s", 0x%06XU, %uU, %d, %uU },' % (sym, off, size, kind, blob))
        blob += size
    o.append("};")
    o.append("/* The lite rom.pak holds the ROM bytes of every row back to back after the packed image (rom_pack.py --fill): row i at blob. */")
    o.append("const unsigned pm_romfill_blob_bytes = %uU;" % blob)
    o.append("const unsigned pm_romfill_n = sizeof(pm_romfill_tab) / sizeof(pm_romfill_tab[0]);")
    return "\n".join(o) + "\n"


def fmt_dst(rows):
    o = ["/* Generated by 3ds/tools/romfill_gen.py. Do not edit. Lite build only: it names the arrays that the lite stubs define. */",
         '#include "pm_romfill.h"']
    for sym, _, _, _ in rows:
        o.append("extern char %s[];" % sym)
    o.append("void* const pm_romfill_dst[] = {")
    for sym, _, _, _ in rows:
        o.append("    %s," % sym)
    o.append("};")
    return "\n".join(o) + "\n"


def build(root, assets, lite=None, Y=None):
    """Returns (rows, notes). rows = [(symbol, off, size, kind)] sorted by ROM offset. Writes stubs into lite when given."""
    vtx_names, bins = scan_sources(root)
    notes = {"vtx_files": 0, "vtx_skip": [], "bin_files": 0, "bin_nofile": 0, "bin_noyaml": [], "bin_nooff": [], "vtx_noyaml": []}
    binsize = {}  # every .pal.bin of the asset root (an unreferenced palette still moves the following 'auto' offsets)
    bdir = os.path.join(assets, "ver/us/build")
    for dp, _, fs in os.walk(bdir):
        for fn in fs:
            if fn.endswith(".pal.bin"):
                binsize[os.path.relpath(os.path.join(dp, fn), bdir).replace("\\", "/")[:-4]] = os.path.getsize(os.path.join(dp, fn))
    # vtx file sizes and declarations
    vtxsize, vtxtext = {}, {}
    for inc in sorted(vtx_names):
        p = os.path.join(assets, "assets/us", inc)
        if not os.path.exists(p):
            notes["vtx_skip"].append((inc, "no file"))
            continue
        with open(p, "r") as f:
            text = f.read()
        try:
            hdr, decls = parse_vtx_file(text)
        except ValueError as e:
            notes["vtx_skip"].append((inc, str(e)))
            continue
        vtxtext[inc] = (text, decls)
        vtxsize[inc[:-len(".vtx.inc.c")]] = sum(n for _, _, n in decls) * 16
    for dp, _, fs in os.walk(os.path.join(assets, "assets/us")):
        for fn in fs:
            if fn.endswith(".vtx.inc.c"):
                rel = os.path.relpath(os.path.join(dp, fn), os.path.join(assets, "assets/us")).replace("\\", "/")
                if rel not in vtxtext:
                    try:
                        with open(os.path.join(dp, fn), "r") as f:
                            vtxsize[rel[:-len(".vtx.inc.c")]] = sum(n for _, _, n in parse_vtx_file(f.read())[1]) * 16
                    except ValueError:
                        pass
    if Y is None:
        Y = load_splat(os.path.join(root, "ver/us/splat.yaml"))
    ents = flatten(Y, binsize, vtxsize)
    # image bins are keyed "<path>.png", palette bins "<path>.pal": re-key for the walk
    by = {}
    for off, typ, path, w, h, size in ents:
        if path is None:
            continue
        key = (path, "vtx" if typ == "vtx" else "pal" if typ == "palette" else "png")
        by.setdefault(key, []).append((off, size))
    rows = []
    for inc, (text, decls) in vtxtext.items():
        name = inc[:-len(".vtx.inc.c")]
        es = by.get((name, "vtx"))
        if not es or es[0][0] is None:
            notes["vtx_noyaml"].append(inc)
            continue
        if len(decls) != 1:
            notes["vtx_skip"].append((inc, "%d arrays in one file" % len(decls)))
            continue
        off = es[0][0]
        _, sym, n = decls[0]
        rows.append((sym, off, n * 16, KIND_VTX))
        notes["vtx_files"] += 1
        if lite:
            dp = os.path.join(lite, "assets/us", inc)
            os.makedirs(os.path.dirname(dp), exist_ok=True)
            with open(dp, "w", newline="\n") as f:
                f.write(vtx_stub(text))
    for fn, sym in sorted(bins.items()):
        p = os.path.join(assets, "ver/us/build", fn + ".bin")
        if not os.path.exists(p):
            notes["bin_nofile"] += 1
            continue
        m = re.match(r"(.*)\.(png|pal)$", fn)
        es = by.get((m.group(1), m.group(2))) if m else None
        if not es:
            notes["bin_noyaml"].append(fn)
            continue
        off = es[0][0]
        if off is None:
            notes["bin_nooff"].append(fn)
            continue
        size = os.path.getsize(p)
        rows.append((sym, off, size, KIND_RAW))
        notes["bin_files"] += 1
        if lite:
            dp = os.path.join(lite, "ver/us/build", fn + ".bin")
            os.makedirs(os.path.dirname(dp), exist_ok=True)
            with open(dp, "wb") as f:
                f.write(bytes(size))
    rows.sort(key=lambda r: (r[1], r[0]))
    return rows, notes


def selftest():
    errs = []
    ymltxt = """segments:
  - name: seg
    type: .data
    dir: ui
    start: 0x100
    subsegments:
    - [0x100, ci4, pic, 8, 8]
    - [auto, palette, pic]
    - [auto, vtx, vv]
"""
    with tempfile.TemporaryDirectory() as td:
        os.makedirs(os.path.join(td, "ver/us"))
        os.makedirs(os.path.join(td, "src"))
        os.makedirs(os.path.join(td, "assets/us/ui"))
        os.makedirs(os.path.join(td, "ver/us/build/ui"))
        with open(os.path.join(td, "ver/us/splat.yaml"), "w") as f:
            f.write(ymltxt)
        with open(os.path.join(td, "src/a.c"), "w") as f:
            f.write('#include "ui/vv.vtx.inc.c"\nINCLUDE_IMG("ui/pic.png", ui_pic_png);\nINCLUDE_PAL("ui/pic.pal", ui_pic_pal);\n')
        with open(os.path.join(td, "assets/us/ui/vv.vtx.inc.c"), "w") as f:
            f.write('#include "common.h"\n\nVtx ui_vv[2] = {\n    {{{ 1, 2, 3 }, 0, { 4, 5 }, { 6, 7, 8, 9 }}},\n    {{{ 1, 2, 3 }, 0, { 4, 5 }, { 6, 7, 8, 9 }}},\n};\n')
        with open(os.path.join(td, "ver/us/build/ui/pic.png.bin"), "wb") as f:
            f.write(bytes(32))
        with open(os.path.join(td, "ver/us/build/ui/pic.pal.bin"), "wb") as f:
            f.write(bytes(32))
        with open(os.path.join(td, "src/b.c"), "w") as f:
            f.write('#if VERSION_JP\nINCLUDE_IMG("ui/pic.png", ui_jp);\n#else\nINCLUDE_IMG("ui/pic2.png", ui_us);\n#endif\n')
        lite = os.path.join(td, "lite")
        Y = {"segments": [{"name": "seg", "type": ".data", "dir": "ui", "start": 0x100, "subsegments": [
            [0x100, "ci4", "pic", 8, 8], ["auto", "palette", "pic"], ["auto", "vtx", "vv"]]}]}  # the host image has no PyYAML
        rows, notes = build(td, td, lite, Y)
        want = [("ui_pic_png", 0x100, 32, 1), ("ui_pic_pal", 0x120, 32, 1), ("ui_vv", 0x140, 32, 0)]
        if rows != want:
            errs.append("rows %r != %r" % (rows, want))
        stub = open(os.path.join(lite, "assets/us/ui/vv.vtx.inc.c")).read()
        if "Vtx ui_vv[2] = {};" not in stub or "1, 2, 3" in stub:
            errs.append("vtx stub wrong: %r" % stub)
        if os.path.getsize(os.path.join(lite, "ver/us/build/ui/pic.png.bin")) != 32 or any(open(os.path.join(lite, "ver/us/build/ui/pic.png.bin"), "rb").read()):
            errs.append("bin stub wrong")
    if errs:
        for e in errs:
            print("FAIL romfill_gen selftest: " + e)
        return 1
    print("romfill_gen selftest ok")
    return 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=".")
    ap.add_argument("--assets", default=None)
    ap.add_argument("--lite", default=None)
    ap.add_argument("--lite-only", action="store_true", help="write the --lite folder only (build.sh), not the two tables")
    ap.add_argument("--check", action="store_true", help="exit 1 when the committed tables differ")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        return selftest()
    root = os.path.abspath(a.root)
    assets = a.assets
    if assets is None:
        assets = root
        if not (os.path.isdir(os.path.join(root, "assets/us")) and os.path.isdir(os.path.join(root, "ver/us/build"))):
            import subprocess
            common = subprocess.check_output(["git", "-C", root, "rev-parse", "--git-common-dir"], text=True).strip()
            assets = os.path.abspath(os.path.join(root, common, ".."))
    rows, notes = build(root, assets, a.lite)
    if a.lite_only:
        print("romfill lite folder %s: %d rows" % (a.lite, len(rows)))
        return 0
    tab, dst = fmt_tab(rows), fmt_dst(rows)
    tp, dp = os.path.join(root, "3ds/src/romfill_tab.c"), os.path.join(root, "3ds/src/romfill_dst.c")
    if a.check:
        bad = 0
        for p, s in ((tp, tab), (dp, dst)):
            if not os.path.exists(p) or open(p, newline="").read() != s:
                print("STALE " + p)
                bad = 1
        return bad
    for p, s in ((tp, tab), (dp, dst)):
        with open(p, "w", newline="\n") as f:
            f.write(s)
    k = {0: 0, 1: 0}
    for r in rows:
        k[r[3]] += 1
    print("romfill rows %d: vtx %d raw %d" % (len(rows), k[0], k[1]))
    print("not covered: vtx skip %d, vtx without yaml offset %d, bin missing file %d, bin without yaml %d, bin without offset %d"
          % (len(notes["vtx_skip"]), len(notes["vtx_noyaml"]), notes["bin_nofile"], len(notes["bin_noyaml"]), len(notes["bin_nooff"])))
    for k2 in ("vtx_skip", "vtx_noyaml", "bin_noyaml", "bin_nooff"):
        for x in notes[k2][:6]:
            print("  %s %s" % (k2, x))
    return 0


if __name__ == "__main__":
    sys.exit(main())
