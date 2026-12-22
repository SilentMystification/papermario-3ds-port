#!/bin/sh
# HOSTTIER: fast
# BOX4: the item draws set their own cycle and alpha compare. draw_coin_sparkles leaves G_CYC_1CYCLE and G_AC_NONE in the
# pipeline, and a later item draw inherited them (box, no alpha test). Checked: appendGfx_item_entity and the popup icon draw
# (cycle then alpha compare, 2 pairs), func_801491E4 (cycle first), and the got-item outline PSO (alpha compare threshold).
# Seeds remove one set call or restore the outline oml: each must FAIL.
S=build3ds/out/box4_seed
mkdir -p $S
pairs() {
    awk -v want="$2" '
        prev ~ /nd_pso_cyc\(G_CYC_1CYCLE\);/ && $0 ~ /nd_pso_alcmp\(G_AC_THRESHOLD\);/ { n++ }
        { prev = $0 }
        END { exit (n == want) ? 0 : 1 }' "$1"
}
fn_cyc() {
    awk '
        prev ~ /^void func_801491E4\(/ && $0 ~ /nd_pso_cyc\(G_CYC_1CYCLE\);/ { n++ }
        { prev = $0 }
        END { exit (n == 1) ? 0 : 1 }' "$1"
}
outline() {
    grep -q '0x00504b51,' "$1" && ! grep -q '0x00504b50,' "$1"
}
pairs src/item_entity.c 2 || { echo "box4 FAIL item_entity.c pairs"; exit 1; }
fn_cyc src/sprite_shading.c || { echo "box4 FAIL func_801491E4 cycle"; exit 1; }
outline src/effects/got_item_outline.c || { echo "box4 FAIL outline oml alpha compare"; exit 1; }
sed '0,/nd_pso_alcmp(G_AC_THRESHOLD);/{/nd_pso_alcmp(G_AC_THRESHOLD);/d}' src/item_entity.c > $S/item_entity.c
if pairs $S/item_entity.c 2; then echo "box4 seed PASS (no FAIL): item draw alcmp removed"; exit 1; fi
sed '/LEAK: PM_CC_WINDOW_5/d' src/sprite_shading.c > $S/sprite_shading.c
if fn_cyc $S/sprite_shading.c; then echo "box4 seed PASS (no FAIL): func_801491E4 cycle removed"; exit 1; fi
sed 's/0x00504b51,/0x00504b50,/' src/effects/got_item_outline.c > $S/got_item_outline.c
if outline $S/got_item_outline.c; then echo "box4 seed PASS (no FAIL): outline alpha compare restored to none"; exit 1; fi
echo "box4 ok 2 item pairs, func_801491E4 cycle, outline threshold; seeded-ok: 3 seeded removals caught (the seed FAIL lines are expected)"
