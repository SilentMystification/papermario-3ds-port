#!/bin/sh
# HOSTTIER: fast
# ROMNORM: rom_norm.py identifies v64, n64 and z64 dumps, matches a padded dump by a cut tail, rejects a non-uniform tail, and writes baserom.z64 for a match.
T=$(mktemp -d) || exit 1
python3 - "$T" <<'EOF' || { echo "romnorm FAIL: synthetic files"; exit 1; }
import hashlib, os, sys
t = sys.argv[1]
base = bytes((i * 7 + (i >> 8) * 13) & 0xFF for i in range(1 << 20))
z = bytearray(base)
z[0:4] = b'\x80\x37\x12\x40'
z = bytes(z)
v = bytearray(len(z)); v[0::2] = z[1::2]; v[1::2] = z[0::2]
n = bytearray(len(z)); n[0::4] = z[3::4]; n[1::4] = z[2::4]; n[2::4] = z[1::4]; n[3::4] = z[0::4]
def w(name, b):
    open(os.path.join(t, name), 'wb').write(bytes(b))
w('z.z64', z); w('v.v64', v); w('n.n64', n)
w('pad.z64', z + b'\xff' * ((2 << 20) - len(z)))
w('bad.z64', z + bytes([1]) * ((2 << 20) - len(z)))
w('junk.bin', b'\x00' * 64)
os.makedirs(os.path.join(t, 'ver', 'tst'))
open(os.path.join(t, 'ver', 'tst', 'checksum.sha1'), 'w').write(hashlib.sha1(z).hexdigest() + '  build/papermario.z64\n')
EOF
R=3ds/tools/rom_norm.py
out=$(python3 $R --root $T --write $T/z.z64 $T/v.v64 $T/n.n64 $T/pad.z64) || { echo "romnorm FAIL: match rc"; echo "$out"; exit 1; }
[ "$(echo "$out" | grep -c 'match=yes region=tst')" = 4 ] || { echo "romnorm FAIL: 4 matches expected"; echo "$out"; exit 1; }
echo "$out" | grep 'pad.z64' | grep -q 'trimmed=yes' || { echo "romnorm FAIL: pad not trimmed"; exit 1; }
cmp -s $T/ver/tst/baserom.z64 $T/z.z64 || { echo "romnorm FAIL: baserom differs from z64"; exit 1; }
python3 $R --root $T $T/bad.z64 >/dev/null && { echo "romnorm FAIL: non-uniform tail matched"; exit 1; }
python3 $R --root $T $T/junk.bin >/dev/null && { echo "romnorm FAIL: unknown magic matched"; exit 1; }
rm -rf "$T"
echo "romnorm ok"
