#!/bin/sh
# HOSTTIER: fast
# INTERP9b: gfx_task_background resets gMatrixListPos before its background anchors, and gfx_draw_frame does not reset it
# (src/main_loop.c). The seeded fault is the old order (reset in gfx_draw_frame only): the check must fail.
chk() {
awk '
  /^void gfx_task_background\(void\) \{/ { inbg = 1 }
  inbg && /gMatrixListPos = 0;/ { bgreset = 1 }
  inbg && /gfx_draw_background\(\);/ { if (bgreset) okbg = 1; inbg = 0 }
  /^void gfx_draw_frame\(void\) \{/ { inf = 1; okf = 1 }
  inf && /gMatrixListPos = 0;/ { badf = 1 }
  inf && /^}/ { inf = 0 }
  END { if (okbg && okf && !badf) print "ok"; else print "fail" }
' "$1"
}
N=build3ds/out; mkdir -p $N
[ "$(chk src/main_loop.c)" = ok ] || { echo "interp9b FAIL: the reset order"; exit 1; }
sed -e '/^    gMatrixListPos = 0; \/\* INTERP9/d' -e 's/^void gfx_draw_frame(void) {$/void gfx_draw_frame(void) {\n    gMatrixListPos = 0;/' src/main_loop.c > $N/interp9b_seed.c
[ "$(chk $N/interp9b_seed.c)" = fail ] || { echo "interp9b FAIL: the seeded fault passed"; exit 1; }
echo "interp9b ok"
