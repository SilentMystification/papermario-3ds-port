#!/bin/sh
# FLAMESIZE, replay rule: the stereo replay and the 60 FPS key copy run the off-screen passes of a frame again, so no off-screen slot may
# keep its pixels into the next frame (pm_gpu.c: every slot is freed at the frame begin and cleared at its first use). A pass that feeds on
# its own last frame (the flame) goes through pm_gpu_side_pass, whose list is in no replay record. One flame step per record however often
# the stream is walked is in flamesize.sh. Seeded faults: the loop that stops at the 8 bit slots, and a side pass that stays in the records.
set -e
rule() { grep -q '^    for (int k = 0; k < OFF_ALL; k++) gs.offs\[k\].base = NULL;' "$1" && ! grep -q 'offs\[k\]\.last\|offs\[i\]\.last' "$1"; }
sed 's/k < OFF_ALL; k++) gs.offs\[k\].base = NULL;/k < OFF_P; k++) gs.offs[k].base = NULL;/' 3ds/src/pm_gpu.c > /tmp/fs_replay_seed.c
if rule /tmp/fs_replay_seed.c; then echo "flamesize_replay seeded fault not seen"; exit 1; fi
rule 3ds/src/pm_gpu.c || { echo "flamesize_replay FAIL: an off-screen slot is kept into the next frame (3ds/src/pm_gpu.c)"; exit 1; }
# the order in pm_gpu_side_pass: the draws before are taken into the records, the pass, its split, the cursors move past it, forced state
side() { awk '/^int pm_gpu_side_pass\(/{on=1} on&&/sr_take\(\);/{a=NR} on&&/^    draw\(\);/{b=NR} on&&/C3D_FrameSplit/{c=NR} on&&/sr_from = ic_from = kc_from = .*numEntries;/{d=NR} on&&/sr_force_all\(\);/{e=NR} on&&/^}/{exit} END{exit !(a&&b>a&&c>b&&d>c&&e>d)}' "$1"; }
sed '/^    sr_from = ic_from = kc_from = .*numEntries;/d' 3ds/src/pm_gpu.c > /tmp/fs_side_seed.c
if side /tmp/fs_side_seed.c; then echo "flamesize_replay side pass seeded fault not seen"; exit 1; fi
side 3ds/src/pm_gpu.c || { echo "flamesize_replay FAIL: the side pass list can be replayed (pm_gpu_side_pass)"; exit 1; }
# no eye write that a replayed list can hold: in the side pass eye_put stands only on the mono line
awk '/^int pm_gpu_side_pass\(/{on=1} on&&/eye_put/&&!/!sr_on \|\| sr_over/{bad=1} on&&/^}/{exit} END{exit bad}' 3ds/src/pm_gpu.c || { echo "flamesize_replay FAIL: the side pass writes the eye in stereo"; exit 1; }
echo "flamesize_replay ok"
