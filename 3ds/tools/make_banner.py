#!/usr/bin/env python3
"""LOCAL-ONLY: make the CIA banner image (256x128) from the game's title screen logo.

    make_banner.py --logo assets/us/mapfs/title/logotype.png --fallback libs/ctr-devkit/cmake/art/banner.png --out build3ds/disc_art/banner.png

The logo (200x112, RGBA) comes from the owner's own ROM extraction (assets/us, git-ignored). It is placed on a fully
transparent background (the logo's own alpha is kept). The output goes to the build folder only and is never committed or shipped: a release package holds no game assets
(build.sh uses the kit placeholder banner when the logo is missing or PM_DISC_ART=0). Needs Pillow; without it (or without the
logo) the fallback is copied.
"""
import argparse
import shutil
import sys
from pathlib import Path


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
    w, h = 256, 128
    bg = Image.new("RGBA", (w, h), (0, 0, 0, 0))  # transparent background
    s = min(w * 0.92 / logo.width, h * 0.92 / logo.height)
    lw, lh = max(1, int(logo.width * s)), max(1, int(logo.height * s))
    logo = logo.resize((lw, lh), Image.LANCZOS)
    bg.alpha_composite(logo, ((w - lw) // 2, (h - lh) // 2))
    bg.save(out)  # RGBA: the png keeps its alpha
    print("make_banner: %s from %s" % (out, a.logo))
    return 0


if __name__ == "__main__":
    sys.exit(main())
