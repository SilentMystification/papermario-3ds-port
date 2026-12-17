#!/usr/bin/env python3
"""TOOLDET9 self-test of bench.py shot_defect (the store-time refusal of a base). Case 1: a zero shot is refused. Case 2: two or more
shots of one picture (a frozen copy) are refused. Case 3: distinct pictures pass. Case 4: one shot is not a repeat. Prints "shotdefect ok"."""
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import bench as B  # noqa: E402


def fail(msg):
    print("shotdefect FAIL " + msg)
    sys.exit(1)


def ppm(d, name, pix):
    (d / name).write_bytes(b"P6\n400 240\n255\n" + pix)


def folder(shots):
    d = Path(tempfile.mkdtemp())
    for i, pix in enumerate(shots):
        ppm(d, "%04d_1_2.ppm" % i, pix)
    return d


def main():
    picture = bytes((i * 7) % 251 + 1 for i in range(288000))
    other = bytes((i * 13) % 241 + 1 for i in range(288000))
    zero = bytes(288000)
    if "zero shot" not in B.shot_defect(folder([picture, zero])):
        fail("case 1: a zero shot was not refused")
    if "repeat" not in B.shot_defect(folder([picture, picture, picture])):
        fail("case 2: three copies of one picture were not refused")
    if B.shot_defect(folder([picture, other])) != "":
        fail("case 3: two distinct pictures were refused")
    if B.shot_defect(folder([picture])) != "":
        fail("case 4: one picture was refused as a repeat")
    print("shotdefect ok")


if __name__ == "__main__":
    main()
