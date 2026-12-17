import sys, struct
want_m = sys.argv[2]; sys.argv[2] = "mac_02_shape"
src_txt = open(sys.argv[3]).read().split("idx = [0]; rows = []")[0]
exec(src_txt)
order = []
def post(a):
    o = P(a); typ, disp, nprop, props, grp = struct.unpack_from(">IIIII", s, o)
    if grp:
        g = P(grp)
        for i in range(be(s, g + 12)): post(be(s, P(be(s, g + 16)) + 4 * i))
    order.append(a)
post(be(s, 0))
for nm in want_m.split(","):
    a = order[names.index(nm)]; o = P(a); grp = be(s, o + 16)
    if not grp: print(nm, "no group"); continue
    m = be(s, P(grp))
    if not m: print(nm, "no mtx"); continue
    mo = P(m); ip = struct.unpack_from(">16h", s, mo); fp = struct.unpack_from(">16H", s, mo + 32)
    v = [ip[i] + fp[i] / 65536.0 for i in range(16)]
    print(nm, ["%.2f" % x for x in v])
