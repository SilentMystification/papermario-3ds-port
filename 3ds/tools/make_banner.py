#!/usr/bin/env python3
"""LOCAL-ONLY: make the CIA banner image (256x128) from the game's title screen logo.

    make_banner.py --logo assets/us/mapfs/title/logotype.png --fallback libs/ctr-devkit/cmake/art/banner.png --out build3ds/disc_art/banner.png

The logo (200x112, RGBA) comes from the owner's own ROM extraction (assets/us, git-ignored). The logo is cropped to its alpha
bounding box first (the transparent margin of the 200x112 image is not part of the logo), then scaled to fit 92 percent of the
256x128 banner (aspect kept). It is pasted so the centre of its box is the centre of the banner: x = (w - lw) // 2, y = (h - lh) // 2.
It is placed on a fully transparent background (the logo's own alpha is kept). The output goes to the build folder only and is never
committed or shipped: a release package holds no game assets
(build.sh uses the kit placeholder banner when the logo is missing or PM_DISC_ART=0). Needs Pillow; without it (or without the
logo) the fallback is copied.
"""
import argparse
import shutil
import sys
from pathlib import Path

W, H = 256, 128  # the banner picture (bannertool makebanner input)
FIT = 0.92  # the logo fills this share of the banner, per axis


def layout(cw, ch, w=W, h=H):
    """Size and paste position of a cropped logo of cw x ch px on a w x h banner (scale keeps the aspect)."""
    s = min(w * FIT / cw, h * FIT / ch)
    lw, lh = max(1, int(cw * s)), max(1, int(ch * s))
    return lw, lh, (w - lw) // 2, (h - lh) // 2


def make(logo):
    """The banner image (RGBA, 256x128) of a logo image (RGBA)."""
    bbox = logo.getchannel("A").getbbox()  # (left, top, right, bottom) of the non-transparent pixels
    if bbox is not None:
        logo = logo.crop(bbox)
    lw, lh, x, y = layout(logo.width, logo.height)
    from PIL import Image
    logo = logo.resize((lw, lh), Image.LANCZOS)
    bg = Image.new("RGBA", (W, H), (0, 0, 0, 0))  # transparent background
    bg.alpha_composite(logo, (x, y))
    return bg


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--logo", required=True)
    ap.add_argument("--fallback", required=True)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    out = Path(a.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    try:
        from PIL import Image
        logo = Image.open(a.logo).convert("RGBA")
    except Exception as e:  # no Pillow, or no logo
        print("make_banner: fallback banner (%s)" % e, file=sys.stderr)
        shutil.copyfile(a.fallback, out)
        return 0
    make(logo).save(out)  # RGBA: the png keeps its alpha
    print("make_banner: %s from %s" % (out, a.logo))
    return 0


if __name__ == "__main__":
    sys.exit(main())
