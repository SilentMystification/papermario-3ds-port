#!/bin/sh
# WINREUSE: the decision of the rotating windows (src/winreuse.c): window to band of rows of an atlas, render on the first frame of a rotation, keep on the others,
# release one frame after the last, capacity of the 14 windows of the file select in any order (3ds/tools/winreuse_test.c). The wiring is read as text: the two rotation
# update functions set the flag and start a generation, render_windows sets the key, draw_box skips the pass for a kept window, the backend keeps the replay rule.
# Seeded fault: the frame test of a kept rectangle removed must print winreuse FAIL.
set -e
mkdir -p /tmp/winreuse_seed
sed 's/ \&\& (e->frame == frame || e->frame + 1 == frame)//' src/winreuse.c > /tmp/winreuse_seed/winreuse.c
cmp -s src/winreuse.c /tmp/winreuse_seed/winreuse.c && { echo "winreuse seed FAIL: sed changed nothing"; exit 1; }
cp include/winreuse.h /tmp/winreuse_seed/
gcc -m32 -w -I include -o /tmp/winreuse_seed/t 3ds/tools/winreuse_test.c /tmp/winreuse_seed/winreuse.c
got=$(/tmp/winreuse_seed/t | head -1 | cut -c1-14); [ "$got" = "winreuse FAIL " ] || { echo "winreuse seeded fault not seen: [$got]"; exit 1; }
gcc -m32 -Wall -Wextra -I include -o /tmp/winreuse_t 3ds/tools/winreuse_test.c src/winreuse.c
/tmp/winreuse_t
n=$(grep -c "DRAW_FLAG_ROTSCALE | DRAW_FLAG_WINREUSE" src/filemenu/filemenu_common.c); [ "$n" = "2" ] || { echo "winreuse FAIL: $n of 2 rotation functions set the flag"; exit 1; }
n=$(grep -c "winreuse_rot_start();" src/filemenu/filemenu_common.c); [ "$n" = "2" ] || { echo "winreuse FAIL: $n of 2 rotation functions start a generation"; exit 1; }
grep -q "gBoxWinKey = (boxFlags & DRAW_FLAG_WINREUSE) ? childWindowID : -1;" src/windows.c || { echo "winreuse FAIL: render_windows does not set the key"; exit 1; }
grep -q "winreuse_pick(winKey" src/draw_box.c || { echo "winreuse FAIL: draw_box does not pick"; exit 1; }
grep -q "} else if (wrMode == WR_RENDER) {" src/draw_box.c || { echo "winreuse FAIL: draw_box renders a kept window"; exit 1; }
grep -q "draw_box_win_frame();" src/main_loop.c || { echo "winreuse FAIL: no frame hook"; exit 1; }
# the replay rule of flamesize_replay.sh stays: the loop is the only reset, the pinned image is put back after it
grep -q '^    for (int k = 0; k < OFF_ALL; k++) gs.offs\[k\].base = NULL;' 3ds/src/pm_gpu.c || { echo "winreuse FAIL: replay rule line changed"; exit 1; }
grep -q 'if (win_pin_live\[j\]) gs.offs\[WIN_PIN_I(j)\].base = win_pin_base\[j\];' 3ds/src/pm_gpu.c || { echo "winreuse FAIL: pinned image not kept"; exit 1; }
ws=$(sed -n 's/^#define WR_ATLAS_W \([0-9]*\) .*/\1/p' include/winreuse.h); ps=$(sed -n 's/^#define WIN_PIN_STRIDE \([0-9]*\) .*/\1/p' 3ds/src/pm_gpu.c)
[ -n "$ws" ] && [ "$ws" = "$ps" ] && [ "$ws" -gt 64 ] && [ "$ws" -lt 320 ] || { echo "winreuse FAIL: atlas stride $ws, backend $ps (65 to 319 and equal)"; exit 1; }
echo "winreuse wiring ok"
