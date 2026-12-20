#!/usr/bin/env python3
"""rom_norm.py: identify an N64 ROM, convert it to big-endian z64, verify it against the decomp checksums.

Usage: python3 3ds/tools/rom_norm.py [--root DIR] [--write] ROM...

Format by the first four bytes (FACT: the decomp ROM header starts with 80 37 12 40 in z64 order):
  z64 (big-endian)     80 37 12 40
  v64 (byte-swapped)   37 80 40 12   (each 16-bit pair swapped)
  n64 (little-endian)  40 12 37 80   (each 32-bit word reversed)

The expected sha1 of a region comes from ver/<region>/checksum.sha1 (first field, the built ROM).
A ROM matches a region when the sha1 of its z64 form equals that value. When the z64 form does not
match, the tool tries the same ROM with a tail cut at 1, 2, 4, 8, 16, 32 or 40 MiB, and only when the cut
tail is all 0x00 or all 0xFF. A cut counts only when its sha1 matches.
--write: write DIR/ver/<region>/baserom.z64 (git-ignored) for each ROM that matches one region.
Output: one line per ROM, FACT/GUESS/OPEN free: the values are read from the file.
"""
import argparse
import hashlib
import os
import sys

MAGIC = {
    b'\x80\x37\x12\x40': 'z64',
    b'\x37\x80\x40\x12': 'v64',
    b'\x40\x12\x37\x80': 'n64',
}
CUT_SIZES = [1 << 20, 2 << 20, 4 << 20, 8 << 20, 16 << 20, 32 << 20, 40 << 20]  # sizes tried for a padded dump


def detect(data):
    return MAGIC.get(bytes(data[:4]))


def to_z64(data, fmt):
    """Return the big-endian (z64) form of the ROM bytes; fmt is 'z64', 'v64' or 'n64'."""
    if fmt == 'z64':
        return bytes(data)
    out = bytearray(len(data))
    if fmt == 'v64':
        out[0::2] = data[1::2]
        out[1::2] = data[0::2]
    elif fmt == 'n64':
        out[0::4] = data[3::4]
        out[1::4] = data[2::4]
        out[2::4] = data[1::4]
        out[3::4] = data[0::4]
    else:
        raise ValueError('unknown format ' + str(fmt))
    return bytes(out)


def header(z):
    """Title (0x20, 20 bytes), game code (0x3B, 4 bytes), region byte (0x3E), version byte (0x3F)."""
    title = bytes(z[0x20:0x34]).decode('latin-1').rstrip(' \x00')
    code = bytes(z[0x3B:0x3F]).decode('latin-1')
    return title, code, '%02x' % z[0x3E], '%02x' % z[0x3F]


def expected_sums(root):
    """Map region name -> expected sha1 from ver/<region>/checksum.sha1 (first field of the first line)."""
    out = {}
    vdir = os.path.join(root, 'ver')
    for name in sorted(os.listdir(vdir)):
        p = os.path.join(vdir, name, 'checksum.sha1')
        if os.path.isdir(os.path.join(vdir, name)) and os.path.isfile(p):
            with open(p) as f:
                first = f.readline().split()
            if first:
                out[name] = first[0].lower()
    return out


def sha1(b):
    return hashlib.sha1(b).hexdigest()


def match(z, sums):
    """Return (region, size_used, data_used) for the first region whose sha1 matches a full or cut form, else None."""
    cands = [(len(z), z)]
    for size in CUT_SIZES:
        if size < len(z):
            tail = z[size:]
            if tail and (tail.count(0) == len(tail) or tail.count(0xFF) == len(tail)):
                cands.append((size, z[:size]))
    for size, d in cands:
        h = sha1(d)
        for region, want in sums.items():
            if h == want:
                return region, size, d
    return None


def process(path, sums, root, write):
    raw = open(path, 'rb').read()
    fmt = detect(raw)
    base = os.path.basename(path)
    if fmt is None:
        print('rom=%s format=unknown size=%d sha1_before=%s match=no' % (base, len(raw), sha1(raw)))
        return 1
    z = to_z64(raw, fmt)
    title, code, rbyte, vbyte = header(z)
    res = match(z, sums)
    if res is None:
        print('rom=%s format=%s size=%d sha1_before=%s sha1_after=%s match=no title=%r code=%r region_byte=%s version_byte=%s'
              % (base, fmt, len(raw), sha1(raw), sha1(z), title, code, rbyte, vbyte))
        return 1
    region, size, d = res
    line = ('rom=%s format=%s size=%d sha1_before=%s sha1_after=%s match=yes region=%s out_size=%d trimmed=%s '
            'title=%r code=%r region_byte=%s version_byte=%s'
            % (base, fmt, len(raw), sha1(raw), sha1(d), region, len(d), 'yes' if size != len(z) else 'no',
               title, code, rbyte, vbyte))
    print(line)
    if write:
        outdir = os.path.join(root, 'ver', region)
        os.makedirs(outdir, exist_ok=True)
        with open(os.path.join(outdir, 'baserom.z64'), 'wb') as f:
            f.write(d)
        print('wrote ver/%s/baserom.z64' % region)
    return 0


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--root', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
    ap.add_argument('--write', action='store_true')
    ap.add_argument('roms', nargs='+')
    a = ap.parse_args(argv)
    root = os.path.abspath(a.root)
    sums = expected_sums(root)
    rc = 0
    for p in a.roms:
        rc |= process(p, sums, root, a.write)
    return rc


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
