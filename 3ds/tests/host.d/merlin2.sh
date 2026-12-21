#!/bin/sh
# HOSTTIER: fast
# MERLIN2: the crystal ball rectangle geometry (src/world/area_mac/mac_01/crystal_ball_gfx.c). The centre and the size line are
# extracted from the source into $N/geom.c, and the test checks the values for 4:3 (w 0) and wide (w 1). Prints `merlin2 ok`.
# Seeded fault: the wide constants set equal to the 4:3 ones must print `merlin2 FAIL`.
F=src/world/area_mac/mac_01/crystal_ball_gfx.c
N=/tmp/merlin2; rm -rf $N; mkdir -p $N/seed
tr -d '\r' < $F | grep -q 'cx = ulx + 8, cy = uly + 8' || { echo "merlin2 FAIL no centre line"; exit 1; }
tr -d '\r' < $F | grep -q 'nd_rect_scis((cx - hx) \* 4, (cy - hy) \* 4, (cx + hx) \* 4, (cy + hy) \* 4' || { echo "merlin2 FAIL no rect line"; exit 1; }
L=$(tr -d '\r' < $F | grep -o 'const s32 hx = w .*dy = w ? [0-9]* : [0-9]*;')
[ -n "$L" ] || { echo "merlin2 FAIL no size line"; exit 1; }
SL=$(printf '%s\n' "$L" | sed 's/ ? 24 : 16/ ? 16 : 16/; s/ ? 19 : 16/ ? 16 : 16/; s/ ? 467 : 700/ ? 700 : 700/; s/ ? 583 : 700/ ? 700 : 700/')
[ "$SL" = "$L" ] && { echo "merlin2 seeded fault not made"; exit 1; }
mk() {
  printf '%s\n' 'typedef int s32;' '#include <stdio.h>' 'static void geom(int w, int ulx, int uly, int *r) {' \
    '    const s32 cx = ulx + 8, cy = uly + 8;' > $1/geom.c
  printf '    %s\n' "$2" >> $1/geom.c
  cat >> $1/geom.c <<'EOF'
    r[0] = hx; r[1] = hy; r[2] = dx; r[3] = dy; r[4] = cx; r[5] = cy;
}
int main(void) {
    static const int want0[6] = {16, 16, 700, 700, 108, 58};
    static const int want1[6] = {24, 19, 467, 583, 108, 58};
    int r[6], bad = 0, i;
    geom(0, 100, 50, r);
    for (i = 0; i < 6; i++) if (r[i] != want0[i]) bad = 1;
    geom(1, 100, 50, r);
    for (i = 0; i < 6; i++) if (r[i] != want1[i]) bad = 1;
    if (bad) { printf("merlin2 FAIL\n"); return 1; }
    printf("merlin2 ok\n");
    return 0;
}
EOF
}
mk $N "$L"
sh 3ds/tools/hostlink.sh -Wall -o $N/t $N/geom.c || { echo "merlin2 FAIL build"; exit 1; }
mk $N/seed "$SL"
sh 3ds/tools/hostlink.sh -Wall -o $N/seed/t $N/seed/geom.c || { echo "merlin2 FAIL seed build"; exit 1; }
case "$($N/seed/t)" in "merlin2 FAIL"*) ;; *) echo "merlin2 seeded fault not seen"; exit 1;; esac
$N/t || exit 1
