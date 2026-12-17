import sys, struct
rom = open(sys.argv[1], "rb").read(); name = sys.argv[2].encode()
AT = 0x1E40020; be = lambda b, o: struct.unpack_from(">I", b, o)[0]
n = be(rom, AT + 0x10) // 28
for i in range(n):
    e = AT + i * 28
    if rom[e:e+16].split(b"\0")[0] == name:
        off = AT + be(rom, e + 0x10); cl = be(rom, e + 0x14); dl = be(rom, e + 0x18); break
src = rom[off:off+cl]
def yay0(src):
    size, link, cnt = be(src,4), be(src,8), be(src,12); out = bytearray(); sp = 16; mask = 0; bits = 0
    while len(out) < size:
        if not mask: bits = be(src, sp); sp += 4; mask = 0x80000000
        if bits & mask: out.append(src[cnt]); cnt += 1
        else:
            pair = (src[link] << 8) | src[link+1]; link += 2; d = pair & 0xfff; k = pair >> 12
            if k == 0: k = src[cnt] + 0x12; cnt += 1
            else: k += 2
            f = len(out) - d - 1
            for _ in range(k): out.append(out[f]); f += 1
        mask >>= 1
    return bytes(out)
s = yay0(src) if src[:4] == b"Yay0" else src
B = 0x80210000; P = lambda a: a - B
def cstr(a):
    o = P(a); return s[o:s.index(b"\0", o)].decode("ascii", "replace")
names = []; ml = P(be(s, 8))
while True:
    a = be(s, ml); ml += 4
    if not a: break
    t = cstr(a); names.append(t)
    if t == "db": break
idx = [0]; rows = []
def node(a, depth, parent):
    o = P(a); typ, disp, nprop, props, grp = struct.unpack_from(">IIIII", s, o)
    kids = []
    if grp:
        g = P(grp); nch, ch = be(s, g + 12), be(s, g + 16)
        for i in range(nch): kids.append(be(s, P(ch) + 4 * i))
    me = {"typ": typ, "depth": depth, "props": {}}
    for i in range(nprop):
        k, dt, v = struct.unpack_from(">III", s, P(props) + 12 * i)
        if k == 0x5C: me["props"]["rm"] = v
        if k == 0x5E and v: me["props"]["tex"] = cstr(v)
        if k == 0x61:
            me["props"].setdefault("bb", []).append(struct.unpack(">f", struct.pack(">I", v))[0])
        if k == 0x5F: me["props"].setdefault("sp", []).append(v)
        if k == 0x60: me["props"].setdefault("gi", []).append(v)
    for c in kids: node(c, depth + 1, me)
    me["idx"] = idx[0]; idx[0] += 1; rows.append(me)
node(be(s, 0), 0, None)
rows.sort(key=lambda r: r["idx"])
for r in rows:
    nm = names[r["idx"]] if r["idx"] < len(names) else "?"
    p = r["props"]; bb = p.get("bb")
    print("%02X %s%-12s typ %d rm %s tex %s bb %s" % (r["idx"], "  " * r["depth"], nm, r["typ"], hex(p["rm"]) if "rm" in p else "-", p.get("tex", "-"),
          " ".join("%.0f" % x for x in bb) if bb else "-"))
if len(sys.argv) > 3:
    want = sys.argv[3].split(",")
    def walk(a):
        o = P(a); typ, disp, nprop, props, grp = struct.unpack_from(">IIIII", s, o); yield a
        if grp:
            g = P(grp)
            for i in range(be(s, g + 12)): yield from walk(be(s, P(be(s, g + 16)) + 4 * i))
    allnodes = list(walk(be(s, 0)))
    # post-order index map
    order = []
    def post(a):
        o = P(a); typ, disp, nprop, props, grp = struct.unpack_from(">IIIII", s, o)
        if grp:
            g = P(grp)
            for i in range(be(s, g + 12)): post(be(s, P(be(s, g + 16)) + 4 * i))
        order.append(a)
    post(be(s, 0))
    for nm in want:
        a = order[names.index(nm)]; o = P(a); disp = be(s, o + 4)
        dl = P(be(s, P(disp))); tris = []; vbuf = {}
        while True:
            w0, w1 = be(s, dl), be(s, dl + 4); op = w0 >> 24; dl += 8
            if op == 0x01:
                n = (w0 >> 12) & 0xff; v0 = ((w0 & 0xff) >> 1) - n; base = P(w1)
                for k in range(n): vbuf[v0 + k] = struct.unpack_from(">hhh", s, base + 16 * k) + tuple(round(q / 32.0, 1) for q in struct.unpack_from(">hh", s, base + 16 * k + 8))
            elif op == 0x05: tris.append(tuple(vbuf[((w0 >> (8 * j)) & 0xff) // 2] for j in (2, 1, 0)))
            elif op == 0x06:
                tris.append(tuple(vbuf[((w0 >> (8 * j)) & 0xff) // 2] for j in (2, 1, 0))); tris.append(tuple(vbuf[((w1 >> (8 * j)) & 0xff) // 2] for j in (2, 1, 0)))
            elif op == 0xDF: break
        print(nm, "tris", len(tris))
        for t in tris: print("  ", t)
