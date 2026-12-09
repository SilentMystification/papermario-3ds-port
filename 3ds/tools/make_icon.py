#!/usr/bin/env python3
"""LOCAL-ONLY: make the HOME icon (48x48) from a chapter emblem.

    make_icon.py --emblem assets/us/effects/gfx/world/ch1.png --out build3ds/disc_art/icon.png

The emblem is the chapter card's medallion: chapter_change.c draws D_0900BE40 (effects/gfx/D_0900BE40_3F7CA0.gfx.inc.c),
which loads the texture D_09003D40_3EFBA0 = effects/gfx/world/ch1.png (src/effects/gfx/chapter_change.c line 29).

The emblem (64x64, LA, from the owner's own ROM extraction, assets/us, git-ignored) is scaled to fit a 40x40 box
(a 4 px margin on each side) and centred on a plain light blue background. The output goes to the build folder
only and is never committed or shipped: a release package holds no game assets. build.sh runs this only when
PM_DISC_ICON=1. Needs Pillow. Without Pillow or the emblem no file is written and the message says why (exit 0).
"""
import argparse
import sys
from pathlib import Path

SIZE = 48
MARGIN = 4
BACKGROUND = (0x64, 0xB5, 0xF6)  # light blue


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--emblem", required=True)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    out = Path(a.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    try:
        from PIL import Image
        emblem = Image.open(a.emblem).convert("RGBA")
    except Exception as e:  # no Pillow, or no emblem: no file, CMake uses LaunchIcon.png
        print("make_icon: no icon written (%s)" % e, file=sys.stderr)
        return 0
    box = SIZE - 2 * MARGIN
    bg = Image.new("RGBA", (SIZE, SIZE), BACKGROUND + (255,))
    s = min(box / emblem.width, box / emblem.height)
    ew, eh = max(1, round(emblem.width * s)), max(1, round(emblem.height * s))
    emblem = emblem.resize((ew, eh), Image.LANCZOS)
    bg.alpha_composite(emblem, ((SIZE - ew) // 2, (SIZE - eh) // 2))
    img = bg.convert("RGB")
    img.save(out, optimize=True)
    print("make_icon: %s %dx%d mode %s from %s" % (out, img.width, img.height, img.mode, a.emblem))
    return 0


if __name__ == "__main__":
    sys.exit(main())
