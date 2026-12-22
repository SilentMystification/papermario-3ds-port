"""modellist_dump.py: list the models of a map shape file with the facts that decide the game-side bounds cull.

CULL7. For each model node of assets/us/mapfs/geom/<map>_shape.bin (uncompressed or Yay0) prints:
  name, type, bounding box size (6 floats of prop 0x61: min xyz, max xyz), baked (an ancestor group has a
  non-identity static transform, so bp->mtx is not identity: model.c load_model_transforms), the script
  calls of the map that move or flag the model (src/world/area_<a>/<map>/*.c, MODEL_<name> in a motion or flag call),
  foliage use (FOLIAGE_MODEL_LIST, moved by TransformFoliage), and the predicted DO_BOUNDS_CULLING flag:
  set at load (model.c:2294) when not baked and every size < 100, cleared on the first dirty update (model.c:2418).

Usage: python3 3ds/tools/modellist_dump.py <repo_root_with_assets_and_src> <map> [<map> ...]
Output: one table per map on stdout. Redirect to build3ds/out/CULL7_models.txt.
"""
import os
import re
import struct
import sys

B = 0x80210000
MOTION = ("TranslateModel", "RotateModel", "ScaleModel", "SetModelFlags", "ClearModelFlags",
          "EnableModel", "TranslateGroup", "RotateGroup", "ScaleGroup", "EnableGroup", "SetGroup")
IDENT = [1.0 if (i % 5 == 0) else 0.0 for i in range(16)]


def yay0(src):
    be = lambda o: struct.unpack_from(">I", src, o)[0]
    size, link, cnt = be(4), be(8), be(12)
    out = bytearray()
    sp = 16
    mask = 0
    bits = 0
    while len(out) < size:
        if not mask:
            bits = be(sp)
            sp += 4
            mask = 0x80000000
        if bits & mask:
            out.append(src[cnt])
            cnt += 1
        else:
            pair = (src[link] << 8) | src[link + 1]
            link += 2
            d = pair & 0xFFF
            k = pair >> 12
            if k == 0:
                k = src[cnt] + 0x12
                cnt += 1
            else:
                k += 2
            f = len(out) - d - 1
            for _ in range(k):
                out.append(out[f])
                f += 1
        mask >>= 1
    return bytes(out)


def load_shape(path):
    raw = open(path, "rb").read()
    return yay0(raw) if raw[:4] == b"Yay0" else raw


def mtx_fixed_to_float(s, p):
    """Mtx at file offset p: 16 hi u16 then 16 lo u16, row-major. Returns 16 floats."""
    out = []
    for k in range(16):
        hi = struct.unpack_from(">H", s, p + 2 * k)[0]
        lo = struct.unpack_from(">H", s, p + 32 + 2 * k)[0]
        v = struct.unpack_from(">i", struct.pack(">I", (hi << 16) | lo))[0]
        out.append(v / 65536.0)
    return out


def is_identity(m):
    return all(abs(m[i] - IDENT[i]) < 1e-6 for i in range(16))


def compose(a, b):
    """row-major 4x4 product a*b"""
    return [sum(a[r * 4 + k] * b[k * 4 + c] for k in range(4)) for r in range(4) for c in range(4)]


def parse_tree(s):
    be = lambda o: struct.unpack_from(">I", s, o)[0]
    P = lambda a: a - B
    names = []
    ml = P(be(8))
    while True:
        a = be(ml)
        ml += 4
        if not a:
            break
        o = P(a)
        t = s[o:s.index(b"\0", o)].decode("ascii", "replace")
        names.append(t)
        if t == "db":
            break
    rows = []
    counter = [0]

    def node(a, depth, mtx_parent, parent_group_info):
        o = P(a)
        typ, disp, nprop, props, grp = struct.unpack_from(">IIIII", s, o)
        props_d = {}
        bb = []
        for i in range(nprop):
            k, dt, v = struct.unpack_from(">III", s, P(props) + 12 * i)
            if k == 0x61:
                bb.append(struct.unpack(">f", struct.pack(">I", v))[0])
            elif k == 0x5C:
                props_d["rm"] = v
            elif k == 0x60:
                props_d.setdefault("gi", []).append(v)
        mtx = mtx_parent
        xform = None
        kids = []
        if grp:
            g = P(grp)
            tm = struct.unpack_from(">I", s, g)[0]
            nch = struct.unpack_from(">I", s, g + 12)[0]
            ch = struct.unpack_from(">I", s, g + 16)[0]
            if tm:
                xform = mtx_fixed_to_float(s, P(tm))
                mtx = compose(xform, mtx_parent)
            for i in range(nch):
                kids.append(struct.unpack_from(">I", s, P(ch) + 4 * i)[0])
        me = {"typ": typ, "depth": depth, "bb": bb, "props": props_d, "baked": not is_identity(mtx) if mtx is not None else False,
              "xform": xform, "nkids": len(kids), "parent_mtx": mtx_parent}
        for c in kids:
            node(c, depth + 1, mtx, props_d.get("gi"))
        me["idx"] = counter[0]
        counter[0] += 1
        rows.append(me)

    I = [float(v) for v in IDENT]
    node(struct.unpack_from(">I", s, 0)[0], 0, I, None)
    rows.sort(key=lambda r: r["idx"])
    for r in rows:
        r["name"] = names[r["idx"]] if r["idx"] < len(names) else "?"
    return rows


def script_uses(root, mapname):
    """returns dict model name -> list of 'file:line call' for motion/flag calls, plus foliage lists."""
    area = mapname.split("_")[0]
    uses = {}
    d = os.path.join(root, "src", "world", "area_%s" % area, mapname)
    if not os.path.isdir(d):
        return uses
    pat_call = re.compile(r"\b(%s)\s*[,(]\s*(MODEL_\w+)" % "|".join(MOTION))
    pat_fol = re.compile(r"FOLIAGE_MODEL_LIST\(([^)]*)\)")
    for fn in sorted(os.listdir(d)):
        if not fn.endswith(".c"):
            continue
        path = os.path.join(d, fn)
        for ln, line in enumerate(open(path, encoding="latin-1"), 1):
            for m in pat_call.finditer(line):
                nm = m.group(2)[len("MODEL_"):]
                uses.setdefault(nm, []).append("%s:%d %s" % (fn, ln, m.group(1)))
            for m in pat_fol.finditer(line):
                for nm in re.findall(r"MODEL_(\w+)", m.group(1)):
                    uses.setdefault(nm, []).append("%s:%d FOLIAGE" % (fn, ln))
    return uses


def main():
    root = sys.argv[1]
    for mapname in sys.argv[2:]:
        path = os.path.join(root, "assets", "us", "mapfs", "geom", "%s_shape.bin" % mapname)
        if not os.path.exists(path):
            print("# %s: no shape file" % mapname)
            continue
        s = load_shape(path)
        rows = parse_tree(s)
        uses = script_uses(root, mapname)
        print("# map %s: %d nodes" % (mapname, len(rows)))
        print("# name type depth bbox_size(x,y,z) baked dobc_predicted script_uses")
        n_model = n_dobc = n_baked = n_used = n_fol = 0
        for r in rows:
            if r["typ"] == 7 or r["typ"] != 2 and len(r["bb"]) != 6:
                continue
            bb = r["bb"]
            if len(bb) == 6:
                sx, sy, sz = bb[3] - bb[0], bb[4] - bb[1], bb[5] - bb[2]
                size = "%.1f,%.1f,%.1f" % (sx, sy, sz)
                small = sx < 100.0 and sy < 100.0 and sz < 100.0
            else:
                size = "-"
                small = False
            dobc = (not r["baked"]) and small and r["typ"] == 2
            u = uses.get(r["name"], [])
            n_model += 1
            n_dobc += dobc
            n_baked += r["baked"]
            n_used += bool(u)
            n_fol += any("FOLIAGE" in x for x in u)
            print("%-10s typ%d d%d %s %s %s %s" % (r["name"], r["typ"], r["depth"], size,
                  "baked" if r["baked"] else "-", "DOBC" if dobc else "-", "; ".join(u) if u else "-"))
        print("# summary %s: entries %d, baked %d, dobc_predicted %d, with script use %d, foliage %d" %
              (mapname, n_model, n_baked, n_dobc, n_used, n_fol))


if __name__ == "__main__":
    main()
