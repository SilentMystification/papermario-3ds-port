import sys, struct
exec(open(sys.argv[3]).read().split("s = yay0(src)")[0].replace("name = sys.argv[2].encode()", "name = b'mac_tex'"))
t = yay0(src) if src[:4] == b"Yay0" else src
o = 0
while o + 0x30 <= len(t):
    h = t[o:o+0x30]; nm = h[:32].split(b"\0")[0].decode()
    aw, mw, ah, mh = struct.unpack_from(">HHHH", h, 0x20); xt = h[0x29]; mfmt = h[0x2B] & 15; mbd = h[0x2C] & 15
    def rsz(w, hh, bd, mip):
        r = w * hh; d = 2; lim = {0: 16, 1: 8, 2: 4, 3: 2}[bd]
        if mip:
            while w // d >= lim and hh // d > 0: r += (w // d) * (hh // d); d *= 2
        return {0: r // 2, 1: r, 2: r * 2, 3: r * 4}[bd]
    afmt = h[0x2B] >> 4; abd = h[0x2C] >> 4
    ms = rsz(mw, mh, mbd, xt == 1); mp = (0x200 if mbd == 1 else 0x20) if mfmt == 2 else 0
    asz = rsz(aw, ah, abd, False) if xt == 3 else 0; ap = ((0x200 if abd == 1 else 0x20) if afmt == 2 else 0) if xt == 3 else 0
    if nm == sys.argv[2]:
        r = t[o+0x30:o+0x30+ms]; ids = []
        for b in r: ids += [b >> 4, b & 15]
        g = [ids[y*mw:(y+1)*mw] for y in range(mh)]
        for idx in (0, 1, 4):
            cells = [(x, y) for y in range(mh) for x in range(mw) if g[y][x] == idx]
            # connected components (4-neighbour) and whether each touches the border
            seen = set(); comps = []
            for c in cells:
                if c in seen: continue
                st = [c]; seen.add(c); n = 0; border = False; xs = []; ys = []
                while st:
                    x, y = st.pop(); n += 1; xs.append(x); ys.append(y)
                    if x in (0, mw-1) or y in (0, mh-1): border = True
                    for dx, dy in ((1,0),(-1,0),(0,1),(0,-1)):
                        q = (x+dx, y+dy)
                        if 0 <= q[0] < mw and 0 <= q[1] < mh and q not in seen and g[q[1]][q[0]] == idx: seen.add(q); st.append(q)
                comps.append((n, border, min(xs), max(xs), min(ys), max(ys)))
            comps.sort(reverse=True)
            print(nm, "idx", idx, "comps", len(comps), "largest", comps[:6])
        break
    o += 0x30 + ms + mp + asz + ap
