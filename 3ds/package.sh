#!/bin/sh
# package.sh [full] [--selftest]: copies the build outputs into SD card trees under build3ds/out/pkg/<variant>/ (no ROM, no asset bytes).
# Tree (variant full), exactly:
#   README.txt
#   sd/3ds/PaperMario/pm_3ds.3dsx
#   sd/cia/pm_3ds.cia
# Inputs: PKG_SRC (default build3ds, or build3ds/lane-$PM_LANE when PM_LANE is set). Output: PKG_OUT (default build3ds/out/pkg/<variant>).
# All inputs are checked before anything is written. The variant folder is removed and rebuilt, so no file of an older run stays.
# The copies are byte copies. The script reads no ROM. --selftest checks the layout on seeded files (no ROM, no build).
SELF=$(cd "$(dirname "$0")" && pwd)/$(basename "$0")
cd "$(dirname "$0")/.." || exit 2
VARIANT=${1:-full}
[ "$VARIANT" = --selftest ] && VARIANT=full
case "$VARIANT" in
    full) ;;
    *) echo "package.sh: unknown variant $VARIANT (only full)" >&2; exit 2 ;;
esac
SRC=${PKG_SRC:-build3ds}
[ -n "$PKG_SRC" ] || { [ -n "$PM_LANE" ] && SRC=build3ds/lane-$PM_LANE; }
OUT=${PKG_OUT:-build3ds/out/pkg/$VARIANT}

# pkg_tree <src> <out>: writes the tree. Exit 1 when an input is missing (nothing written).
pkg_tree() {
    for f in pm_3ds.3dsx pm_3ds.cia; do
        [ -f "$1/$f" ] || { echo "package.sh: missing $1/$f (build first)" >&2; return 1; }
    done
    rm -rf "$2"
    mkdir -p "$2/sd/3ds/PaperMario" "$2/sd/cia" || return 1
    cp -f "$1/pm_3ds.3dsx" "$2/sd/3ds/PaperMario/pm_3ds.3dsx" || return 1
    cp -f "$1/pm_3ds.cia" "$2/sd/cia/pm_3ds.cia" || return 1
    cat > "$2/README.txt" <<'EOF'
Paper Mario (3DS port), variant full.

Copy the folder sd/ onto the root of the SD card. It holds:
  3ds/PaperMario/pm_3ds.3dsx   the game for the Homebrew Launcher
  cia/pm_3ds.cia               the game for FBI (install from SD)

The game reads your own US ROM at run time. Copy it to
  3ds/PaperMario/papermario.z64
on the SD card (big-endian .z64). This package holds no ROM and no game asset.
EOF
}

# selftest: the tree of a seeded run has exactly the expected files, with equal bytes; a rerun drops a stale file;
# a missing input fails without writing.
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
    rm -rf "$T"; echo "package selftest ok (tree: README.txt, sd/3ds/PaperMario/pm_3ds.3dsx, sd/cia/pm_3ds.cia)"
}

if [ "$1" = --selftest ]; then selftest; exit $?; fi
pkg_tree "$SRC" "$OUT" || exit 1
echo "package: $OUT ($(cd "$OUT" && find . -type f | wc -l) files)"
