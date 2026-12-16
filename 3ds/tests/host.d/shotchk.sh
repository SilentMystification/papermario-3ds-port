#!/bin/sh
# TOOLDET3: shot_lost (3ds/include/pm_shotchk.h) tells a lost DMA copy from a landed one. The buffer holds 0x5A before the copy.
# Cases: all 0x5A gives 1 (lost); all 0x5A with byte 37 = 0x00 gives 0 (landed); all 0x00 gives 0.
# Prints `shotchk ok` only when the real header passes the 3 cases and the seeded fault (SHOTCHK_FAULT, tests byte 0 only)
# gives the wrong answer on case 2. Also checks that dump_shot uses GX_RequestDma and no GX_TextureCopy.
N=/tmp/shotchk; rm -rf $N; mkdir -p $N
fail=0
cat > $N/t.c <<'EOT'
#include <stdio.h>
#include "pm_shotchk.h"
int main(void) {
    unsigned char a[64], b[64], c[64];
    int r1, r2, r3;
    int i;
    for (i = 0; i < 64; i++) { a[i] = 0x5A; b[i] = 0x5A; c[i] = 0x00; }
    b[37] = 0x00;
    r1 = shot_lost(a, 64, 0x5A);
    r2 = shot_lost(b, 64, 0x5A);
    r3 = shot_lost(c, 64, 0x5A);
    printf("%d %d %d\n", r1, r2, r3);
    return 0;
}
EOT
gcc -m32 -w -I3ds/include -o $N/t $N/t.c || { echo "shotchk FAIL build"; exit 1; }
res=$($N/t) || { echo "shotchk FAIL run"; exit 1; }
[ "$res" = "1 0 0" ] || { echo "shotchk FAIL cases ($res)"; fail=1; }
gcc -m32 -w -DSHOTCHK_FAULT -I3ds/include -o $N/tf $N/t.c || { echo "shotchk FAIL build fault"; exit 1; }
resf=$($N/tf) || { echo "shotchk FAIL run fault"; exit 1; }
[ "$resf" != "1 0 0" ] || { echo "shotchk seed not caught"; fail=1; }
# dump_shot: the DMA copy, and no direct TextureCopy
s=$(awk '/^static void dump_shot\(void\)/ {on=1} on {print} on && /^}/ {exit}' 3ds/src/pm_gpu.c | tr -d '\r')
echo "$s" | grep -q "GX_RequestDma(" || { echo "shotchk FAIL no GX_RequestDma in dump_shot"; fail=1; }
echo "$s" | grep -q "GX_TextureCopy" && { echo "shotchk FAIL GX_TextureCopy in dump_shot"; fail=1; }
[ "$fail" = 0 ] || exit 1
echo "shotchk ok"
