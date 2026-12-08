#!/bin/sh
# MOVETEST: movement determinism on the real game code (3ds/tests/movetest/mt_sim.c). Each property has a seeded fault that must break it.
D=/tmp/movetest; rm -rf $D; mkdir -p $D
fail() { echo "movetest FAIL $1"; exit 1; }
sh 3ds/tests/movetest/mt_build.sh $D/b > $D/build.txt 2>&1 || { tail -20 $D/build.txt; fail build; }
S=$D/b/mt_sim
trace() { $1 trace $2 $3 1 ${4:-0} > $D/$5 2> $D/$5.err || { grep -m3 FAIL $D/$5; fail "trace $5"; }; }
$S input || fail input
trace $S 0 1 0 native
# the run covers walking, jumping, AI states, frozen enemies and a battle start (enc 3 = pre battle): else the equal traces prove nothing
read -r c px x pz z j jumps s susp a states < $D/native.err
[ "$x" -gt 200 ] && [ "$jumps" -gt 0 ] && [ "$susp" -gt 0 ] && [ "$states" != 0 ] && grep -q ' enc 3,' $D/native || fail "coverage: $(cat $D/native.err)"
# 1: same seed and same inputs give bit equal positions
trace $S 0 1 0 again; cmp -s $D/native $D/again || fail "two equal runs differ"
# 2: the display mode changes no logic result
trace $S 1 1 0 wide; cmp -s $D/native $D/wide || fail "Widescreen differs from Native: $(cmp $D/native $D/wide)"
trace $S 2 1 0 full; cmp -s $D/native $D/full || fail "Fullscreen differs from Native: $(cmp $D/native $D/full)"
for m in 0 1 2; do $S freeze $m > $D/freeze$m || fail "freeze run $m"; done
grep -q ' 0$' $D/freeze0 && grep -q ' 1$' $D/freeze0 || fail "freeze grid has one result only"
cmp -s $D/freeze0 $D/freeze1 || fail "off screen freeze: Widescreen differs from Native"
cmp -s $D/freeze0 $D/freeze2 || fail "off screen freeze: Fullscreen differs from Native"
# 3: the demo starts from a fixed seed on every boot
trace $S 0 0x9e3779b1 0 boot2; cmp -s $D/native $D/boot2 || fail "the boot seed changes the demo"
# 4: the console pad (no A, B, Z, Start) changes nothing in the demo
trace $S 0 1 1 noise; cmp -s $D/native $D/noise || fail "the console pad changes the demo"
# seeded faults: <name> <file> <sed script>
seed() {
    mkdir -p $D/$1/$(dirname $2)
    sed "$3" $2 > $D/$1/$2
    cmp -s $2 $D/$1/$2 && fail "seed $1 changed nothing"
    sh 3ds/tests/movetest/mt_build.sh $D/$1/b $D/$1 > $D/$1/build.txt 2>&1 || { tail -20 $D/$1/build.txt; fail "seed $1 build"; }
}
seed freeze src/encounter.c 's/pm_get_logic_screen_coords(/get_screen_coords(/'
$D/freeze/b/mt_sim freeze 1 > $D/freeze_s || fail "seed freeze run"
cmp -s $D/freeze0 $D/freeze_s && fail "seed freeze: the drawn position in the freeze rule was not seen"
seed target src/cam_main.c 's/pm_get_logic_screen_coords(CAM_DEFAULT, cam->targetPos/get_screen_coords(CAM_DEFAULT, cam->targetPos/'
trace $D/target/b/mt_sim 1 1 0 target_s; cmp -s $D/native $D/target_s && fail "seed target: the drawn target position was not seen"
seed demoseed src/state_demo.c '/gRandSeed = DEMO_RAND_SEED/d'
trace $D/demoseed/b/mt_sim 0 1 0 boot1_s; trace $D/demoseed/b/mt_sim 0 0x9e3779b1 0 boot2_s
cmp -s $D/boot1_s $D/boot2_s && fail "seed demoseed: the boot seed was not seen"
# 5: a skipped draw. Draw code calls the random number generator, so the demo loop skips no draw.
gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o $D/fskip 3ds/tests/movetest/mt_fskip.c && $D/fskip || fail fskip
grep -q 'pm_fs1_allowed(pm_demo_state())) {' 3ds/src/pm_main.c || fail "pm_main.c FS1 does not ask pm_fs1_allowed"
# the other logic reads of a screen position use the N64 view
[ "$(grep -c 'pm_get_logic_screen_coords(' src/battle/camera.c)" = 2 ] && [ "$(grep -c 'pm_get_logic_screen_coords(' src/battle/partner/parakarry.c)" = 2 ] &&
    grep -q 'pm_get_logic_screen_coords(' src/world/common/enemy/ai/SpinyAI.inc.c && grep -q 'pm_get_logic_screen_coords(' src/world/area_mgm/mgm_02/npc.c ||
    fail "a logic site reads the drawn screen position"
echo "movetest ok: 270 steps equal over runs, 3 display modes, 2 boot seeds, pad noise; freeze grid $(wc -l < $D/freeze0) points equal; 3 seeded faults seen"
