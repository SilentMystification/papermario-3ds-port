#!/bin/sh
# HOSTTIER: slow
# MOVETEST: movement determinism on the real game code (3ds/tests/movetest/mt_sim.c). Each property has a seeded fault that must break it.
D=/tmp/movetest; rm -rf $D; mkdir -p $D
fail() { echo "movetest FAIL $1"; exit 1; }
sh 3ds/tests/movetest/mt_build.sh $D/b > $D/build.txt 2>&1 || { tail -20 $D/build.txt; fail build; }
S=$D/b/mt_sim
# trace <binary> <mode> <boot seed> <pad noise> <output> [script] [steps]
trace() { $1 trace $2 $3 ${6:-0} ${4:-0} ${7:-270} > $D/$5 2> $D/$5.err || { grep -m3 FAIL $D/$5; fail "trace $5"; }; }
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
# 3: each demo scene starts from the seed the N64 has there (emulator recording), on every boot; the end of the loop sets none
i=0; for v in ad3e0c55 6a86cbb8 936c3816 d1950cd0 a15c5319 4a3800f5 a5c473ce b0523f42 fe31e540 33f3daca 7fe87c8c 1b44642b fd2adf68 86fa0ed4 a6e5ec19 9ed04514 acf8f63f 87cbbe5b 00000001; do echo "$i $v"; i=$((i + 1)); done > $D/seeds_n64
$S seeds 1 > $D/seeds || fail "seeds run"
cmp -s $D/seeds_n64 $D/seeds || fail "demo scene seeds differ from the N64 recording: $(diff $D/seeds_n64 $D/seeds | head -4)"
# every demo input script: equal over the 3 display modes and 2 boot seeds; it drives the stick, and it moves the player (not script 10,
# nok_12 part 2: it starts with the hammer, whose end waits for a sprite event that the host has not)
for k in 0 1 2 3 4 5 6 7 8 9 10 11; do
    trace $S 0 1 0 sc$k $k 900
    trace $S 1 0x9e3779b1 0 sc${k}w $k 900
    trace $S 2 77 0 sc${k}f $k 900
    cmp -s $D/sc$k $D/sc${k}w && cmp -s $D/sc$k $D/sc${k}f || fail "demo script $k differs between display modes or boot seeds"
    read -r c px x pz z rest < $D/sc$k.err
    grep -qvE ' in [0-9a-f]+ 0 0 ps ' $D/sc$k || fail "demo script $k never moves the stick"
    [ $k = 10 ] || [ "$x" != 0 ] || [ "$z" != 0 ] || fail "demo script $k moves nothing"
done
# the boot seed
trace $S 0 0x9e3779b1 0 boot2; cmp -s $D/native $D/boot2 || fail "the boot seed changes the demo"
# 4: the console pad (no A, B, Z, Start) changes nothing in the demo
trace $S 0 1 1 noise; cmp -s $D/native $D/noise || fail "the console pad changes the demo"
# 5: cheats left on in RAM (speed x2, no battles, moon jump, infinite HP, FP, star power) change nothing in the demo
MT_CHEATS=1 $S trace 0 1 0 0 270 > $D/cheats 2> $D/cheats.err || { grep -m3 FAIL $D/cheats; fail "cheat trace"; }
cmp -s $D/native $D/cheats || fail "a cheat changes the demo: $(cmp $D/native $D/cheats)"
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
seed demoseed src/state_demo.c '/gRandSeed = DemoRandSeeds/d'
trace $D/demoseed/b/mt_sim 0 1 0 boot1_s; trace $D/demoseed/b/mt_sim 0 0x9e3779b1 0 boot2_s
cmp -s $D/boot1_s $D/boot2_s && fail "seed demoseed: the boot seed was not seen"
seed cheat 3ds/src/pm_dbg_game.c 's/if (demo_on()) { spd.on = 0; return; }//'
MT_CHEATS=1 $D/cheat/b/mt_sim trace 0 1 0 0 270 > $D/cheat_s 2> $D/cheat_s.err
cmp -s $D/native $D/cheat_s && fail "seed cheat: a cheat in the demo was not seen"
# a skipped draw. Draw code calls the random number generator, so the demo loop skips no draw.
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -I 3ds/include -o $D/fskip 3ds/tests/movetest/mt_fskip.c && $D/fskip || fail fskip
grep -q 'pm_fs1_allowed(pm_demo_state())) {' 3ds/src/pm_main.c || fail "pm_main.c FS1 does not ask pm_fs1_allowed"
# the other logic reads of a screen position use the N64 view
[ "$(grep -c 'pm_get_logic_screen_coords(' src/battle/camera.c)" = 2 ] && [ "$(grep -c 'pm_get_logic_screen_coords(' src/battle/partner/parakarry.c)" = 2 ] &&
    grep -q 'pm_get_logic_screen_coords(' src/world/common/enemy/ai/SpinyAI.inc.c && grep -q 'pm_get_logic_screen_coords(' src/world/area_mgm/mgm_02/npc.c ||
    fail "a logic site reads the drawn screen position"
# 6: byte order of the collision and camera zone data of every map (the port swap, then the real loader)
{ printf '#include "common.h"\n#include <string.h>\nstatic void swap_hit_section(u8* hit, u32 size, u32 off);\n'
  for fn in rbe w32 swap_u32s swap_u16s swap_hit_section swap_hit_file; do
      tr -d '\r' < 3ds/src/pm_map.c | awk -v f=" $fn" '/^static / && index($0, f "(") && !/;$/ { on = 1 } on { print } on && /^}/ { exit }'
  done
  printf 'void mt_swap_hit_file(u8* hit, u32 size) { swap_hit_file(hit, size); }\n'; } > $D/hitswap.c
HF="-m32 -w -O1 -msse2 -mfpmath=sse -ffp-contract=off -ffunction-sections -fdata-sections -fsigned-char -fno-strict-aliasing -fwrapv -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -DVERSION=us -D_MIPS_SZLONG=32 -Dnullptr=NULL -I 3ds/include -I 3ds/stub_include -I 3ds/tools/gbi_inc -I include -I src -I assets/us -I ver/us/build/include"
sh 3ds/tools/hostlink.sh $HF -Wl,--gc-sections -o $D/mt_hit 3ds/tests/movetest/mt_hit.c $D/hitswap.c src/collision.c -lm || fail "hit build"
$D/mt_hit assets/us/mapfs/geom/*_hit.bin || fail "hit data"
sed '/swap_u16s(hit + vertOff, numVerts \* 3);/d' $D/hitswap.c > $D/hitswap_s.c
cmp -s $D/hitswap.c $D/hitswap_s.c && fail "seed hit changed nothing"
sh 3ds/tools/hostlink.sh $HF -Wl,--gc-sections -o $D/mt_hit_s 3ds/tests/movetest/mt_hit.c $D/hitswap_s.c src/collision.c -lm || fail "seed hit build"
$D/mt_hit_s assets/us/mapfs/geom/mac_00_hit.bin > $D/hit_s.txt && fail "seed hit: unswapped vertices were not seen"
echo "movetest ok: 270 steps equal over runs, 3 display modes, 2 boot seeds, pad noise; 18 N64 scene seeds; 12 demo scripts; freeze grid $(wc -l < $D/freeze0) points equal; cheats off in the demo; 5 seeded faults seen"
