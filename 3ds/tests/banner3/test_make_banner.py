#!/usr/bin/env python3
"""Host test of 3ds/tools/make_banner.py: the logo's alpha box is centred in the 256x128 banner (within 1 px in x and y).

A synthetic RGBA logo with an off-centre alpha box is built first. The real logo (assets/us/mapfs/title/logotype.png)
is tested too when it exists; without it that case prints SKIP (the owner's extraction is git-ignored).
Needs Pillow (python3 -c "import PIL"). Exit 1 on a failure.

Run: python3 3ds/tests/banner3/test_make_banner.py
"""
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))

from PIL import Image  # noqa: E402

import make_banner  # noqa: E402

# the owner's extraction: the worktree copy, or PM_LOGO (the main folder's assets/ when this is a worktree)
REAL_LOGO = os.environ.get("PM_LOGO") or os.path.join(HERE, "..", "..", "..", "assets", "us", "mapfs", "title", "logotype.png")


def centre_error(img):
    """(dx, dy): the alpha bbox centre of img minus the canvas centre, in px."""
    l, t, r, b = img.getchannel("A").getbbox()
    return (l + r) / 2.0 - img.width / 2.0, (t + b) / 2.0 - img.height / 2.0


def synthetic_logo():
    """200x112 RGBA: a solid box at (30, 10)-(120, 70) on a transparent field, so the alpha box is off centre."""
    im = Image.new("RGBA", (200, 112), (0, 0, 0, 0))
    for y in range(10, 70):
        for x in range(30, 120):
            im.putpixel((x, y), (200, 120, 40, 255))
    return im


class MakeBannerCentre(unittest.TestCase):
    def assert_centred(self, logo, name):
        out = make_banner.make(logo)
        self.assertEqual(out.size, (256, 128))
        dx, dy = centre_error(out)
        self.assertLessEqual(abs(dx), 1.0, "%s: x off by %.2f px" % (name, dx))
        self.assertLessEqual(abs(dy), 1.0, "%s: y off by %.2f px" % (name, dy))
        # the logo fills 92 percent of the banner on its limiting axis
        l, t, r, b = out.getchannel("A").getbbox()
        self.assertTrue(max(r - l, b - t) >= 0.9 * 128 - 1 or r - l >= 0.9 * 256 - 1, name)
        print("banner centre %s: dx %.2f dy %.2f px" % (name, dx, dy))

    def test_synthetic(self):
        self.assert_centred(synthetic_logo(), "synthetic")

    def test_real_logo(self):
        if not os.path.isfile(REAL_LOGO):
            print("SKIP real logo: %s missing" % REAL_LOGO)
            return
        self.assert_centred(Image.open(REAL_LOGO).convert("RGBA"), "logotype.png")


if __name__ == "__main__":
    unittest.main(verbosity=1)
