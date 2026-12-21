#!/bin/sh
# HOSTTIER: fast
# REGION1: region_census.py reads seeded splat files. A row whose size differs between us and pal is counted as a size difference.
# The census is read only: it writes its output under the seed folder only.
D=/tmp/regcen_seed; rm -rf $D; mkdir -p $D/ver/us $D/ver/pal $D/ver/jp
US='segments:
  - name: main
    type: code
    start: 0x0000
    subsegments:
    - [0x0000, c, code_a]
    - [0x0100, vtx, a]
    - [0x0200, vtx, b]
    - [0x0300, gfx, c]
'
PAL='segments:
  - name: main
    type: code
    start: 0x0000
    subsegments:
    - [0x0000, c, code_a]
    - [0x0100, vtx, a]
    - [0x0240, vtx, b]
    - [0x0300, gfx, c]
'
printf '%s' "$US" > $D/ver/us/splat.yaml
printf '%s' "$US" > $D/ver/jp/splat.yaml
printf '%s' "$PAL" > $D/ver/pal/splat.yaml
python3 3ds/tools/region_census.py --root $D --out $D/seeded.txt >/dev/null || { echo "region_census FAIL: exit of the seeded run"; exit 1; }
# a: pal size 0x140 against 0x100; b: pal size 0xC0 against 0x100; c: last row of the ROM, no size
grep -q '^rows all3 size differs: 2$' $D/seeded.txt && grep -q '^rows all3 size unknown (last row): 1$' $D/seeded.txt || { echo "region_census FAIL: seeded pal row not shown as a size difference"; cat $D/seeded.txt; exit 1; }
cp $D/ver/us/splat.yaml $D/ver/pal/splat.yaml
python3 3ds/tools/region_census.py --root $D --out $D/same.txt >/dev/null || { echo "region_census FAIL: exit of the same-file run"; exit 1; }
grep -q '^rows all3 size differs: 0$' $D/same.txt || { echo "region_census FAIL: equal files show a size difference"; cat $D/same.txt; exit 1; }
echo "region_census ok: seeded pal size differences 2, equal files 0"
