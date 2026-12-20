#!/bin/sh
# package.sh [full|aio] [--selftest]: copies the build outputs into SD card trees under build3ds/out/pkg/<variant>/ (no asset bytes).
# Tree (both variants), exactly:
#   README.txt
#   sd/3ds/PaperMario/pm_3ds.3dsx
#   sd/cia/pm_3ds.cia
# full: the build holds no ROM. The user copies the ROM to the SD card. Refused when the build was made with PM_ROMPAK=1.
# aio (all-in-one, S3): the build was made with PM_ROMPAK=1, so its romfs holds rom.pak (the ROM bytes of the user's ROM).
#   Refused when the build has no rompak.stamp. This package holds ROM bytes: never commit or share it.
# Inputs: PKG_SRC (default build3ds, or build3ds/lane-$PM_LANE when PM_LANE is set). Output: PKG_OUT (default build3ds/out/pkg/<variant>).
# All inputs are checked before anything is written. The variant folder is removed and rebuilt, so no file of an older run stays.
# The copies are byte copies. The script reads no ROM. --selftest checks the layouts on seeded files (no ROM, no build).
# Header variants (PM_HEADER, build.sh; not implemented here): the variant name gets the header as a suffix, one per
# combination of the lite toggle and the header: full-n3ds, full-o3ds, lite-n3ds, lite-o3ds (aio-n3ds, aio-o3ds). The CIA of
# n3ds is sd/cia/pm_3ds.cia; the CIA of o3ds is sd/cia/pm_3ds_o3ds.cia (its build folder has that file, not pm_3ds.cia).
SELF=$(cd "$(dirname "$0")" && pwd)/$(basename "$0")
cd "$(dirname "$0")/.." || exit 2
VARIANT=${1:-full}
[ "$VARIANT" = --selftest ] && VARIANT=full
case "$VARIANT" in
    full|aio) ;;
    *) echo "package.sh: unknown variant $VARIANT (full or aio)" >&2; exit 2 ;;
esac
SRC=${PKG_SRC:-build3ds}
[ -n "$PKG_SRC" ] || { [ -n "$PM_LANE" ] && SRC=build3ds/lane-$PM_LANE; }
OUT=${PKG_OUT:-build3ds/out/pkg/$VARIANT}

# variant_check <src> <variant>: exit 1 when the build does not match the variant (nothing written).
variant_check() {
    if [ "$2" = full ] && [ -e "$1/rompak.stamp" ]; then
        echo "package.sh: $1 was built with PM_ROMPAK=1 (it holds the ROM): use variant aio" >&2; return 1
    fi
    if [ "$2" = aio ] && [ "$(cat "$1/rompak.stamp" 2>/dev/null)" != rom.pak ]; then
        echo "package.sh: variant aio needs a build with PM_ROMPAK=1 ($1/rompak.stamp)" >&2; return 1
    fi
    return 0
}

# pkg_tree <src> <out> <variant>: writes the tree. Exit 1 when an input is missing or the variant does not match (nothing written).
pkg_tree() {
    for f in pm_3ds.3dsx pm_3ds.cia; do
        [ -f "$1/$f" ] || { echo "package.sh: missing $1/$f (build first)" >&2; return 1; }
    done
    variant_check "$1" "$3" || return 1
    rm -rf "$2"
    mkdir -p "$2/sd/3ds/PaperMario" "$2/sd/cia" || return 1
    cp -f "$1/pm_3ds.3dsx" "$2/sd/3ds/PaperMario/pm_3ds.3dsx" || return 1
    cp -f "$1/pm_3ds.cia" "$2/sd/cia/pm_3ds.cia" || return 1
    if [ "$3" = aio ]; then
        cat > "$2/README.txt" <<'EOF'
Paper Mario (3DS port), variant aio (all-in-one).

Copy the folder sd/ onto the root of the SD card. It holds:
  3ds/PaperMario/pm_3ds.3dsx   the game for the Homebrew Launcher
  cia/pm_3ds.cia               the game for FBI (install from SD)

This package holds the game ROM bytes (from your own US ROM). No separate ROM file is needed.
The ROM bytes are the packed ranges of the game code and data, not the whole ROM. Do not share this package.
EOF
    else
        cat > "$2/README.txt" <<'EOF'
Paper Mario (3DS port), variant full.

Copy the folder sd/ onto the root of the SD card. It holds:
  3ds/PaperMario/pm_3ds.3dsx   the game for the Homebrew Launcher
  cia/pm_3ds.cia               the game for FBI (install from SD)

The game reads your own US ROM at run time. Copy it to
  3ds/PaperMario/papermario.z64
on the SD card (big-endian .z64). This package holds no ROM and no game asset.
EOF
    fi
}

# selftest: the tree of a seeded run has exactly the expected files, with equal bytes; a rerun drops a stale file;
# a missing input fails without writing; the variant checks refuse the wrong build.
selftest() {
    T=build3ds/out/pkg_selftest; rm -rf "$T"; mkdir -p "$T/src"
    printf 'seed-3dsx' > "$T/src/pm_3ds.3dsx"; printf 'seed-cia' > "$T/src/pm_3ds.cia"
    PKG_SRC=$T/src PKG_OUT=$T/out sh "$SELF" full > /dev/null 2>&1 || { echo "FAIL package selftest: run exit"; return 1; }
    mkdir -p "$T/out/sd/old"; printf x > "$T/out/sd/old/stale.bin"
    PKG_SRC=$T/src PKG_OUT=$T/out sh "$SELF" full > /dev/null 2>&1 || { echo "FAIL package selftest: rerun exit"; return 1; }
    want=$(printf '%s\n' ./README.txt ./sd/3ds/PaperMario/pm_3ds.3dsx ./sd/cia/pm_3ds.cia)
    got=$(cd "$T/out" && find . -type f | LC_ALL=C sort)
    [ "$got" = "$want" ] || { echo "FAIL package selftest: tree list: $got"; return 1; }
    cmp -s "$T/src/pm_3ds.3dsx" "$T/out/sd/3ds/PaperMario/pm_3ds.3dsx" && cmp -s "$T/src/pm_3ds.cia" "$T/out/sd/cia/pm_3ds.cia" \
        || { echo "FAIL package selftest: copy bytes differ"; return 1; }
    rm -f "$T/src/pm_3ds.cia"
    if PKG_SRC=$T/src PKG_OUT=$T/out2 sh "$SELF" full > /dev/null 2>&1; then echo "FAIL package selftest: missing input passed"; return 1; fi
    [ -e "$T/out2" ] && { echo "FAIL package selftest: missing input wrote a tree"; return 1; }
    printf 'seed-cia' > "$T/src/pm_3ds.cia"
    # aio: refused without the stamp; accepted with it; full refuses a stamped build
    if PKG_SRC=$T/src PKG_OUT=$T/out3 sh "$SELF" aio > /dev/null 2>&1; then echo "FAIL package selftest: aio without stamp passed"; return 1; fi
    [ -e "$T/out3" ] && { echo "FAIL package selftest: aio without stamp wrote a tree"; return 1; }
    printf 'rom.pak\n' > "$T/src/rompak.stamp"
    PKG_SRC=$T/src PKG_OUT=$T/out3 sh "$SELF" aio > /dev/null 2>&1 || { echo "FAIL package selftest: aio run exit"; return 1; }
    got=$(cd "$T/out3" && find . -type f | LC_ALL=C sort)
    [ "$got" = "$want" ] || { echo "FAIL package selftest: aio tree list: $got"; return 1; }
    if PKG_SRC=$T/src PKG_OUT=$T/out4 sh "$SELF" full > /dev/null 2>&1; then echo "FAIL package selftest: full with stamp passed"; return 1; fi
    rm -rf "$T"; echo "package selftest ok (tree: README.txt, sd/3ds/PaperMario/pm_3ds.3dsx, sd/cia/pm_3ds.cia; variants full, aio)"
}

if [ "$1" = --selftest ]; then selftest; exit $?; fi
pkg_tree "$SRC" "$OUT" "$VARIANT" || exit 1
echo "package: $OUT ($(cd "$OUT" && find . -type f | wc -l) files)"
