#!/bin/sh
# shape_pathcmp.sh <rom> <rom> <assets_dir> <out_dir>: ASSETS11 equivalence of the shape files (.nds, .seam, .dlc) of all maps.
# Runs the converter (3ds/src/nd_shape_conv.c, the code of pm_setup on the console and of the PC build) in three ways in the
# pm3ds-host:1 container: ROM mode (reads <rom> at the asset offsets, as pm_setup does), bin mode (reads <assets_dir>/us/mapfs/geom/*_shape.bin with assets_dir = the repo assets folder,
# the decoded assets), and -O0 against -O2 of the ROM mode. Writes <out_dir>/cmp.txt: the file counts and every differing file.
# Not a host unit: the ROM is not in the host test container. Prints "shapepath ok <n> files" when all compares are byte-equal.
set +e
rom=$1; ad=$2; od=$3
[ -f "$rom" ] && [ -d "$ad" ] && mkdir -p "$od" || { echo "usage: shape_pathcmp.sh <rom> <assets_dir> <out_dir>" >&2; exit 2; }
W=$(cd "$(dirname "$0")/../.." && pwd); ROM=$(cd "$(dirname "$rom")" && pwd)/$(basename "$rom"); AD=$(cd "$ad" && pwd); OD=$(cd "$od" && pwd)
MSYS_NO_PATHCONV=1 docker run --rm -v "$OD:/r" pm3ds-host:1 sh -c 'rm -rf /r/*'
cat > "$OD/run.sh" <<'IN'
set +e
FL="-DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I /work/3ds/tools/gbi_inc -I /work/include -I /work/ver/us/build/include -I /work/3ds/include -I /work/3ds/stub_include"
FP="-msse2 -mfpmath=sse -ffp-contract=off -fexcess-precision=standard"
SRC="/work/3ds/tools/nd_shape_conv_main.c /work/3ds/src/nd_shape_conv.c /work/3ds/src/nd_seam.c /work/3ds/src/nd_dlc.c"
gcc -m32 -O0 -w $FP $FL -DND_SC_VK_BITS=13 -o /tmp/c0 $SRC -lm -lpthread
gcc -m32 -O2 -w $FP $FL -DND_SC_VK_BITS=13 -o /tmp/c2 $SRC -lm -lpthread
gcc -m32 -O2 -w -mfpmath=387 -ffp-contract=off -fexcess-precision=standard $FL -DND_SC_VK_BITS=13 -o /tmp/c3 $SRC -lm -lpthread
mkdir -p /r/rom0 /r/rom2 /r/bin /r/rom387
/tmp/c3 /base /r/rom387 rom 4 > /r/c3.txt 2>/dev/null
/tmp/c0 /base /r/rom0 rom 4 > /r/c0.txt 2>/dev/null
/tmp/c2 /base /r/rom2 rom 4 > /r/c2.txt 2>/dev/null
/tmp/c2 /base /r/bin bin 4 > /r/bin.txt 2>/dev/null
d1=$(diff -rq /r/rom0 /r/rom2 | wc -l); d2=$(diff -rq /r/rom2 /r/bin | wc -l)
n=$(ls /r/rom2 | wc -l)
echo "maps $(sed -n 1p /r/c2.txt | cut -d' ' -f3) files $n"
echo "diff_opt_O0_O2 $d1"
echo "diff_rom_bin $d2"
echo "diff_sse_x87 $(diff -rq /r/rom2 /r/rom387 | wc -l)"
diff -rq /r/rom2 /r/rom387 || true
diff -rq /r/rom2 /r/bin || true
IN
MSYS_NO_PATHCONV=1 docker run --rm -v "$W:/work:ro" -v "$ROM:/base/ver/us/baserom.z64:ro" -v "$AD:/base/assets:ro" -v "$OD:/r" -v "$OD/run.sh:/run.sh:ro" -w /tmp pm3ds-host:1 sh /run.sh > "$OD/cmp.txt" 2>&1; echo "docker rc $?" >> "$OD/cmp.txt"
cat "$OD/cmp.txt"
grep -q '^diff_opt_O0_O2 0$' "$OD/cmp.txt" && grep -q '^diff_rom_bin 0$' "$OD/cmp.txt" && grep -q '^diff_sse_x87 0$' "$OD/cmp.txt" && grep -q '^maps 489 files 1467$' "$OD/cmp.txt" && echo "shapepath ok 1467 files" || { echo "shapepath FAIL"; exit 1; }
