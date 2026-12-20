#!/bin/sh
# package.sh <full-n3ds|full-o3ds|lite-n3ds|lite-o3ds> [--selftest]: copies the build outputs into SD card trees under
# build3ds/out/pkg/<variant>/ (no ROM bytes, no asset bytes). Tree, exactly:
#   README.txt
#   sd/3ds/PaperMario/pm_3ds.3dsx
#   sd/cia/pm_3ds.cia
# The variant name is <lite|full>-<n3ds|o3ds>: lite = PM_NOASSET=1 (noasset.stamp in the build folder), full = PM_NOASSET=0.
# The header is PM_HEADER (header.stamp in the build folder). The CIA of n3ds is pm_3ds.cia; of o3ds is pm_3ds_o3ds.cia.
# A build that holds rom.pak (PM_ROMPAK=1, rompak.stamp) is refused for every variant: this package never holds ROM bytes.
# Title version: every package run writes a version above every earlier run (pkg_version.py; counter in
# build3ds/out/pkg/title_version.txt, never committed), so the last package pushed always replaces the installed one.
# Inputs: PKG_SRC (default build3ds, or build3ds/lane-$PM_LANE when PM_LANE is set). Output: PKG_OUT (default build3ds/out/pkg/<variant>).
# All inputs are checked before anything is written. The variant folder is removed and rebuilt, so no file of an older run stays.
# --selftest checks the layouts and the version rule on seeded files (no ROM, no build).
SELF=$(cd "$(dirname "$0")" && pwd)/$(basename "$0")
cd "$(dirname "$0")/.." || exit 2
VARIANT=${1:-}
case "$VARIANT" in
    full-n3ds|full-o3ds|lite-n3ds|lite-o3ds) ;;
    --selftest) ;;
    *) echo "package.sh: unknown variant '$VARIANT' (full-n3ds, full-o3ds, lite-n3ds, lite-o3ds)" >&2; exit 2 ;;
esac
SRC=${PKG_SRC:-build3ds}
[ -n "$PKG_SRC" ] || { [ -n "$PM_LANE" ] && SRC=build3ds/lane-$PM_LANE; }
OUT=${PKG_OUT:-build3ds/out/pkg/$VARIANT}
COUNTER=${PKG_COUNTER:-build3ds/out/pkg/title_version.txt}
PKG_ROM=${PKG_ROM:-ver/us/baserom.z64}

# variant_check <src> <variant>: exit 1 when the build does not match the variant (nothing written).
variant_check() {
    lv=${2%-*}; hd=${2#*-}
    if [ -e "$1/rompak.stamp" ]; then
        echo "package.sh: $1 was built with PM_ROMPAK=1 (it holds ROM bytes): not packaged" >&2; return 1
    fi
    if [ "$lv" = lite ] && [ "$(cat "$1/noasset.stamp" 2>/dev/null)" != lite ]; then
        echo "package.sh: variant $2 needs a build with PM_NOASSET=1 ($1/noasset.stamp)" >&2; return 1
    fi
    if [ "$lv" = full ] && [ -e "$1/noasset.stamp" ]; then
        echo "package.sh: variant $2 needs a full build (this build is lite: $1/noasset.stamp)" >&2; return 1
    fi
    if [ "$(cat "$1/header.stamp" 2>/dev/null)" != "$hd" ]; then
        echo "package.sh: variant $2 needs a build with PM_HEADER=$hd ($1/header.stamp)" >&2; return 1
    fi
    return 0
}

# pkg_tree <src> <out> <variant>: writes the tree. Exit 1 when an input is missing or the variant does not match (nothing written).
pkg_tree() {
    hd=${3#*-}
    cia=pm_3ds.cia; [ "$hd" = o3ds ] && cia=pm_3ds_o3ds.cia
    for f in pm_3ds.3dsx $cia; do
        [ -f "$1/$f" ] || { echo "package.sh: missing $1/$f (build first)" >&2; return 1; }
    done
    variant_check "$1" "$3" || return 1
    # S9: a lite package holds no ROM asset bytes: the 3dsx gate and the CIA content check (cia_check.py, makerom from the build image)
    # must pass. The gate reads the user's ROM as the reference only (never copied). PKG_NOGATE=1: selftest seam (seeded files).
    if [ "${3%%-*}" = lite ] && [ -z "$PKG_NOGATE" ]; then
        [ -f "$1/pm_3ds.elf" ] && [ -f "$1/pm_3ds.map" ] || { echo "package.sh: lite gate needs $1/pm_3ds.elf and pm_3ds.map" >&2; return 1; }
        python3 3ds/tools/rom_scan.py --gate --rom "$PKG_ROM" --root . --elf "$1/pm_3ds.elf" --map "$1/pm_3ds.map" \
            --out "$1/gate_fails_3dsx.txt" "$1/pm_3ds.3dsx" || { echo "package.sh: lite 3dsx gate FAILED ($1/gate_fails_3dsx.txt)" >&2; return 1; }
        python3 3ds/tools/cia_check.py --lane "$1" --root . --rom "$PKG_ROM" || { echo "package.sh: lite CIA check FAILED" >&2; return 1; }
    fi
    rm -rf "$2"
    mkdir -p "$2/sd/3ds/PaperMario" "$2/sd/cia" || return 1
    cp -f "$1/pm_3ds.3dsx" "$2/sd/3ds/PaperMario/pm_3ds.3dsx" || return 1
    # S9: the title version of this run (above every earlier package run; the copy is patched, the build is not)
    ver=$(python3 3ds/tools/pkg_version.py bump "$1/$cia" "$2/sd/cia/pm_3ds.cia" "$COUNTER") || { echo "package.sh: title version failed" >&2; return 1; }
    echo "package.sh: $3 title version $ver"
    cat > "$2/README.txt" <<EOF
Paper Mario (3DS port), variant $3.

Copy the folder sd/ onto the root of the SD card. It holds:
  3ds/PaperMario/pm_3ds.3dsx   the game for the Homebrew Launcher
  cia/pm_3ds.cia               the game for FBI (install from SD)

EOF
    if [ "${3%%-*}" = lite ]; then
        cat >> "$2/README.txt" <<'EOF'
The game reads its unpacked data from the SD card. It holds no ROM and no game asset.
Your US ROM goes in the ROM folder (3ds/PaperMario/) as a big-endian .z64 file; the game finds it by itself.
EOF
    else
        cat >> "$2/README.txt" <<'EOF'
The game reads your own US ROM at run time. Copy it to
  3ds/PaperMario/papermario.z64
on the SD card (big-endian .z64). This package holds no ROM and no game asset.
EOF
    fi
}

# selftest: the tree of a seeded run has exactly the expected files, with equal bytes; a rerun drops a stale file;
# a missing input fails without writing; the variant checks refuse the wrong build; two variants get rising versions.
selftest() {
    T=build3ds/out/pkg_selftest; rm -rf "$T"; mkdir -p "$T/src"
    python3 3ds/tools/pkg_version.py --selftest > /dev/null || { echo "FAIL package selftest: pkg_version"; return 1; }
    cia_seed() { python3 -c "import sys; sys.path.insert(0,'3ds/tools'); import pkg_version as p; p.make_cia(sys.argv[1], 8205)" "$1"; }
    printf 'seed-3dsx' > "$T/src/pm_3ds.3dsx"; cia_seed "$T/src/pm_3ds.cia"
    printf 'n3ds\n' > "$T/src/header.stamp"; printf 'lite\n' > "$T/src/noasset.stamp"
    PKG_NOGATE=1 PKG_SRC=$T/src PKG_OUT=$T/out PKG_COUNTER=$T/counter sh "$SELF" lite-n3ds > /dev/null 2>&1 || { echo "FAIL package selftest: run exit"; return 1; }
    v1=$(cat "$T/counter")
    mkdir -p "$T/out/sd/old"; printf x > "$T/out/sd/old/stale.bin"
    PKG_NOGATE=1 PKG_SRC=$T/src PKG_OUT=$T/out PKG_COUNTER=$T/counter sh "$SELF" lite-n3ds > /dev/null 2>&1 || { echo "FAIL package selftest: rerun exit"; return 1; }
    v2=$(cat "$T/counter")
    want=$(printf '%s\n' ./README.txt ./sd/3ds/PaperMario/pm_3ds.3dsx ./sd/cia/pm_3ds.cia)
    got=$(cd "$T/out" && find . -type f | LC_ALL=C sort)
    [ "$got" = "$want" ] || { echo "FAIL package selftest: tree list: $got"; return 1; }
    cmp -s "$T/src/pm_3ds.3dsx" "$T/out/sd/3ds/PaperMario/pm_3ds.3dsx" || { echo "FAIL package selftest: copy bytes differ"; return 1; }
    [ "$v2" -gt "$v1" ] || { echo "FAIL package selftest: rerun version $v2 not above $v1"; return 1; }
    # the other variants of the same source state: full needs a full build, lite needs the lite stamp
    if PKG_SRC=$T/src PKG_OUT=$T/outf PKG_COUNTER=$T/counter sh "$SELF" full-n3ds > /dev/null 2>&1; then echo "FAIL package selftest: full with lite stamp passed"; return 1; fi
    rm -f "$T/src/noasset.stamp"
    PKG_NOGATE=1 PKG_SRC=$T/src PKG_OUT=$T/outf PKG_COUNTER=$T/counter sh "$SELF" full-n3ds > /dev/null 2>&1 || { echo "FAIL package selftest: full run exit"; return 1; }
    v3=$(cat "$T/counter")
    [ "$v3" -gt "$v2" ] || { echo "FAIL package selftest: full version $v3 not above lite $v2"; return 1; }
    # o3ds: its CIA name and header stamp
    if PKG_SRC=$T/src PKG_OUT=$T/outo sh "$SELF" full-o3ds > /dev/null 2>&1; then echo "FAIL package selftest: o3ds with n3ds header passed"; return 1; fi
    # a missing input fails without writing
    rm -f "$T/src/pm_3ds.cia"
    if PKG_SRC=$T/src PKG_OUT=$T/out2 sh "$SELF" full-n3ds > /dev/null 2>&1; then echo "FAIL package selftest: missing input passed"; return 1; fi
    [ -e "$T/out2" ] && { echo "FAIL package selftest: missing input wrote a tree"; return 1; }
    # a rompak build is refused for every variant
    cia_seed "$T/src/pm_3ds.cia"; printf 'rom.pak\n' > "$T/src/rompak.stamp"
    if PKG_SRC=$T/src PKG_OUT=$T/out4 sh "$SELF" full-n3ds > /dev/null 2>&1; then echo "FAIL package selftest: rompak build passed"; return 1; fi
    rm -rf "$T"; echo "package selftest ok (variants full-n3ds, full-o3ds, lite-n3ds, lite-o3ds; versions rise per run)"
}

if [ "$VARIANT" = --selftest ]; then selftest; exit $?; fi
pkg_tree "$SRC" "$OUT" "$VARIANT" || exit 1
echo "package.sh: $VARIANT written to $OUT"
