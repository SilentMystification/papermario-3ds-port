#!/bin/sh
# MOVETEST: build mt_sim from the real game files into $1. $2 (optional) names a source tree of seeded copies that go before the real files.
set -e
OUT=$1
SEED=$2
mkdir -p $OUT
F="-m32 -w -O1 -ffunction-sections -fdata-sections -fsigned-char -fno-strict-aliasing -fwrapv -msse2 -mfpmath=sse -ffp-contract=off -fno-builtin -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -DVERSION=us -D_MIPS_SZLONG=32 -Dnullptr=NULL -I 3ds/include -I 3ds/stub_include -I 3ds/tools/gbi_inc -I include -I src -I assets/us -I ver/us/build/include"
SRC="src/43F0.c src/input.c src/evt/demo_api.c src/evt/evt.c src/evt/script_list.c src/world/area_mac/mac_00/demo.c src/world/area_nok/nok_12/demo.c src/world/area_isk/isk_04/demo.c
 src/world/area_tik/tik_03/demo.c src/world/area_trd/trd_09/demo.c src/world/area_jan/jan_04/demo.c src/world/area_kzn/kzn_02/demo.c
 src/world/area_nok/nok_02/demo.c src/world/area_kkj/kkj_11/demo.c src/world/area_arn/arn_08/demo.c src/world/area_kkj/kkj_26/demo.c
 src/state_demo.c
 src/77480.c src/7B440.c src/7BB60.c src/7E9D0.c src/world/actions.c src/world/action/idle.c src/world/action/walk.c src/world/action/jump.c
 src/world/action/land.c src/world/action/slide.c src/world/action/spin.c src/world/action/step_up.c src/world/action/misc.c
 src/world/action/hammer.c src/world/action/hit_lava.c src/world/action/hit_fire.c src/world/action/knockback.c src/world/action/spin_jump.c
 src/world/action/tornado_jump.c src/world/action/use_tweester.c src/world/action/use_munchlesia.c src/world/action/use_spinning_flower.c
 src/world/action/sneaky_parasol.c src/enemy_ai.c src/npc.c src/npc_collision.c src/encounter.c src/cam_main.c src/cam_mode_no_interp.c
 src/os/perspective.c src/os/lookatref.c src/os/guOrtho.c src/os/sins.c src/os/coss.c 3ds/src/pm_gu.c
 3ds/src/pm_dbg_game.c"
OBJS=""
for f in $SRC 3ds/tests/movetest/mt_sim.c 3ds/tests/movetest/mt_stubs.c 3ds/tests/movetest/mt_noop.c; do
    o=$OUT/$(echo $f | tr / _ | sed 's/\.c$/.o/')
    s=$f
    if [ -n "$SEED" ] && [ -f $SEED/$f ]; then s=$SEED/$f; fi
    gcc $F -I $(dirname $f) -c -o $o $s &
    OBJS="$OBJS $o"
done
wait
objcopy --globalize-symbol=gWorldNpcList $OUT/src_npc.o
# one trap per function that no file defines (the link of the first try names them)
LINK="gcc -m32 -no-pie -Wl,--gc-sections"
if ! $LINK -o $OUT/mt_sim $OBJS -lm 2> $OUT/ld.txt; then
    grep -o 'undefined reference to .*' $OUT/ld.txt | sed 's/.*to .//; s/.$//' | LC_ALL=C sort -u > $OUT/undef.txt
    [ -s $OUT/undef.txt ] || { cat $OUT/ld.txt; exit 1; }
    awk 'BEGIN { print ".text" } { printf ".globl %s\n%s:\n pushl $n_%s\n call mt_trap\n.pushsection .rodata\nn_%s: .asciz \"%s\"\n.popsection\n", $1, $1, $1, $1, $1 }' $OUT/undef.txt > $OUT/traps.s
    gcc -m32 -c -o $OUT/traps.o $OUT/traps.s
    $LINK -o $OUT/mt_sim $OBJS $OUT/traps.o -lm
fi
