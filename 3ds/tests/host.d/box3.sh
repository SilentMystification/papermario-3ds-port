#!/bin/sh
# HOSTTIER: fast
# BOX3: instance 0 of imgfx is shared. Every imgfx_appendGfx_component(0, ...) draw must follow an imgfx_update(0, IMGFX_CLEAR, ...)
# (the reset of flags, meshType and renderType; a draw with no reset takes the coverage flag 0x400 of the last user).
# Sites: item_entity.c (coin sparkle), pulse_stone.c, entity_model.c (two draws). 4 draws in all.
# A seed removes one reset: the check must print FAIL.
check() {
    awk -v want="$2" '
        prev ~ /imgfx_update\(0, IMGFX_CLEAR/ && $0 ~ /imgfx_appendGfx_component\(0,/ { paired++ }
        $0 ~ /imgfx_appendGfx_component\(0,/ { total++ }
        { prev = $0 }
        END { exit (paired == want && total == want) ? 0 : 1 }' "$1"
}
check src/item_entity.c 1 || { echo "box3 FAIL item_entity.c"; exit 1; }
check src/pulse_stone.c 1 || { echo "box3 FAIL pulse_stone.c"; exit 1; }
check src/entity_model.c 2 || { echo "box3 FAIL entity_model.c"; exit 1; }
mkdir -p /tmp/box3_seed
sed '/imgfx_update(0, IMGFX_CLEAR/d' src/item_entity.c > /tmp/box3_seed/item_entity.c
if check /tmp/box3_seed/item_entity.c 1; then echo "box3 seed PASS (no FAIL): item_entity reset removed"; exit 1; fi
sed '0,/imgfx_update(0, IMGFX_CLEAR/{/imgfx_update(0, IMGFX_CLEAR/d}' src/entity_model.c > /tmp/box3_seed/entity_model.c
if check /tmp/box3_seed/entity_model.c 2; then echo "box3 seed PASS (no FAIL): entity_model first reset removed"; exit 1; fi
echo "box3 ok 4 draws reset; seeded-ok: 2 seeded resets caught (the seed FAIL lines are expected)"
