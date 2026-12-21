#!/bin/sh
# HOSTTIER: fast
# FLAMESIZE, replay rule: the stereo replay and the 60 FPS key copy run the off-screen passes of a frame again, so no off-screen slot may
# keep its pixels into the next frame (pm_gpu.c: every slot is freed at the frame begin and cleared at its first use). The flame is a
# record of the stream (nd_flame.c), one step per frame however often the stream is walked: flamesize.sh.
# Seeded fault: the loop that stops at the 8 bit slots.
set -e
rule() { grep -q '^    for (int k = 0; k < OFF_ALL; k++) gs.offs\[k\].base = NULL;' "$1" && ! grep -q 'offs\[k\]\.last\|offs\[i\]\.last' "$1"; }
sed 's/k < OFF_ALL; k++) gs.offs\[k\].base = NULL;/k < OFF_P; k++) gs.offs[k].base = NULL;/' 3ds/src/pm_gpu.c > /tmp/fs_replay_seed.c
if rule /tmp/fs_replay_seed.c; then echo "flamesize_replay seeded fault not seen"; exit 1; fi
rule 3ds/src/pm_gpu.c || { echo "flamesize_replay FAIL: an off-screen slot is kept into the next frame (3ds/src/pm_gpu.c)"; exit 1; }
echo "flamesize_replay ok"
