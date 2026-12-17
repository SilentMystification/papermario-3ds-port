import sys, struct
exec(open(sys.argv[3]).read().split("s = yay0(src)")[0].replace("name = sys.argv[2].encode()", "name = b'mac_tex'"))
t = yay0(src) if src[:4] == b"Yay0" else src
o = 0; want = sys.argv[2].split(",")
while o + 0x30 <= len(t):
    h = t[o:o+0x30]; nm = h[:32].split(b"\0")[0].decode("ascii", "replace")
    aw, mw, ah, mh = struct.unpack_from(">HHHH", h, 0x20); xt = h[0x29]; cmb = h[0x2A]
    afmt, mfmt = h[0x2B] >> 4, h[0x2B] & 15; abd, mbd = h[0x2C] >> 4, h[0x2C] & 15
    def rsz(w, hh, bd, mip):
        r = w * hh; d = 2
        lim = {0: 16, 1: 8, 2: 4, 3: 2}[bd]
        if mip:
            while w // d >= lim and hh // d > 0: r += (w // d) * (hh // d); d *= 2
        return {0: r // 2, 1: r, 2: r * 2, 3: r * 4}[bd]
    ms = rsz(mw, mh, mbd, xt == 1); mp = (0x200 if mbd == 1 else 0x20) if mfmt == 2 else 0
    asz = rsz(aw, ah, abd, False) if xt == 3 else 0; ap = ((0x200 if abd == 1 else 0x20) if afmt == 2 else 0) if xt == 3 else 0
    if nm in want:
        r = t[o+0x30:o+0x30+ms]; pal = t[o+0x30+ms:o+0x30+ms+mp]
        print(nm, "main %dx%d fmt %d bd %d extra %d cmb %02x aux %dx%d fmt %d bd %d" % (mw, mh, mfmt, mbd, xt, cmb, aw, ah, afmt, abd))
        if mfmt == 2:
            idx = [b >> 4 for b in r[:mw*mh//2] for _ in (0,)] if False else None
            ids = []
            for b in r[:(mw*mh)//(2 if mbd == 0 else 1)]:
                ids += [b >> 4, b & 15] if mbd == 0 else [b]
            pe = [struct.unpack_from(">H", pal, 2*i)[0] for i in range(len(pal)//2)]
            from collections import Counter
            c = Counter(ids)
            for i, n in sorted(c.items(), key=lambda x: -x[1]):
                v = pe[i]; print("  idx %2d n %4d rgb %2d %2d %2d a %d" % (i, n, v >> 11, (v >> 6) & 31, (v >> 1) & 31, v & 1))
        elif mfmt == 0 and mbd == 2:
            from collections import Counter
            c = Counter(struct.unpack_from(">H", r, 2*i)[0] & 1 for i in range(mw*mh)); print("  rgba16 alpha counts", dict(c))
        else: print("  fmt not decoded here")
    o += 0x30 + ms + mp + asz + ap
