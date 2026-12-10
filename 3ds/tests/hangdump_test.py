#!/usr/bin/env python3
"""Host test of 3ds/tools/hangdump.py (the kit dump tool). A synthetic dump: a good draw and one bad texture address.
The tool must name the bad one. No console.

Run: python3 3ds/tests/hangdump_test.py
"""
import io
import os
import struct
import sys
import tempfile
import unittest
from contextlib import redirect_stdout

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.join(HERE, "..", "tools")
sys.path.insert(0, TOOLS)
import hangdump  # noqa: E402

KIT = os.path.join(TOOLS, "..", "..", "libs", "ctr-devkit", "tools")
sys.path.insert(0, os.path.abspath(KIT))
import ctrdk_dump as cd  # noqa: E402

ID = {name: rid for rid, name in cd.REG_NAMES.items()}


def enc(name, values):
    rid = ID[name]
    extra = len(values) - 1
    words = [values[0], rid | (extra << 20)] + list(values[1:])
    if extra & 1:
        words.append(0)
    return b"".join(struct.pack("<I", w) for w in words)


BASE = 0x20000000
GOOD = (enc("GPUREG_COLORBUFFER_LOC", [0x20010000 >> 3])
        + enc("GPUREG_ATTRIBBUFFERS_LOC", [BASE >> 3])
        + enc("GPUREG_INDEXBUFFER_CONFIG", [0x800])
        + enc("GPUREG_NUMVERTICES", [4]))
BAD_TEX = enc("GPUREG_TEXUNIT0_ADDR1", [0x30000000 >> 3])


class HangDumpTest(unittest.TestCase):
    def dump(self, data):
        d = tempfile.mkdtemp()
        with open(os.path.join(d, "regions.txt"), "w") as f:
            f.write("color 1F010000 20010000 1000\nvbuf 1F000000 20000000 1000\nidx 1F000800 20000800 20 bytes\n")
        with open(os.path.join(d, "list_e4.bin"), "wb") as f:
            f.write(data)
        with open(os.path.join(d, "region_idx.bin"), "wb") as f:
            f.write(struct.pack("<4H", 0, 1, 2, 3))
        buf = io.StringIO()
        with redirect_stdout(buf):
            rc = hangdump.main([d])
        return buf.getvalue().splitlines(), rc

    def test_good_list_has_no_fault(self):
        out, rc = self.dump(GOOD)
        self.assertEqual(rc, 0, out)
        self.assertEqual(out[-1], "no address or bound fault in the list")

    def test_bad_texture_address_is_named(self):
        out, rc = self.dump(GOOD + BAD_TEX)
        self.assertEqual(rc, 1)
        self.assertIn("GPUREG_TEXUNIT0_ADDR1", out[-1])
        self.assertIn("30000000", out[-1])


if __name__ == "__main__":
    unittest.main(verbosity=1)
