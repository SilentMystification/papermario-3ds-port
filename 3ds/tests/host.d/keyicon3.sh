#!/bin/sh
# HOSTTIER: fast
# KEYICON3: key item icons. (1) hud_element_set_script clears the script-owned flags (INVISIBLE, FLIPX, FLIPY, ANTIALIASING)
# before the new script runs. (2) pause_items_draw_contents sets DROP_SHADOW and FILTER_TEX on the element it draws, and the
# empty-list icon (HID 19) gets its own clear and script reset. (3) ITEM_NONE is skipped as an unresolved slot (it maps to Present).
# Each check must pass on the tree; each seed (one line removed from a copy) must FAIL.
set_has() {
    awk '
        /^void hud_element_set_script\(/ { inside = 1 }
        inside && /HUD_ELEMENT_FLAG_INVISIBLE \| HUD_ELEMENT_FLAG_FLIPX \| HUD_ELEMENT_FLAG_FLIPY \| HUD_ELEMENT_FLAG_ANTIALIASING/ { found = 1 }
        inside && /hud_element_load_script\(hudElement, anim\)/ { inside = 0 }
        END { exit found ? 0 : 1 }' "$1"
}
icon_reset_has() {
    awk '
        /if \(isNone\) \{/ { armed = 1; n = 0 }
        armed { n++ }
        armed && /itemIcon = gPauseItemsHIDs\[19\];/ { s = 1 }
        armed && s && /hud_element_clear_flags\(itemIcon, HUD_ELEMENT_FLAG_DROP_SHADOW\);/ { c = 1 }
        armed && s && /hud_element_set_script\(itemIcon, gPauseItemsHudScripts\[19\]\);/ { r = 1 }
        armed && /\} else \{/ { armed = 0 }
        END { exit (c && r) ? 0 : 1 }' "$1"
}
skip_none_has() {
    grep -q 'itemID == ITEM_INVALID || itemID == ITEM_NONE' "$1"
}
set_has src/hud_element.c || { echo "keyicon3 FAIL hud_element.c set_script clear"; exit 1; }
icon_reset_has src/pause/pause_items.c || { echo "keyicon3 FAIL pause_items.c HID 19 reset"; exit 1; }
skip_none_has src/pause/pause_items.c || { echo "keyicon3 FAIL pause_items.c ITEM_NONE skip"; exit 1; }
mkdir -p build3ds/out/keyicon3_seed
grep -v 'HUD_ELEMENT_FLAG_INVISIBLE | HUD_ELEMENT_FLAG_FLIPX' src/hud_element.c > build3ds/out/keyicon3_seed/hud_element.c
if set_has build3ds/out/keyicon3_seed/hud_element.c; then echo "keyicon3 seed PASS (no FAIL): set_script clear removed"; exit 1; fi
grep -v 'hud_element_clear_flags(itemIcon, HUD_ELEMENT_FLAG_DROP_SHADOW);' src/pause/pause_items.c > build3ds/out/keyicon3_seed/pause_items.c
if icon_reset_has build3ds/out/keyicon3_seed/pause_items.c; then echo "keyicon3 seed PASS (no FAIL): HID 19 clear removed"; exit 1; fi
grep -v 'itemID == ITEM_INVALID || itemID == ITEM_NONE' src/pause/pause_items.c > build3ds/out/keyicon3_seed/pause_items2.c
if skip_none_has build3ds/out/keyicon3_seed/pause_items2.c; then echo "keyicon3 seed PASS (no FAIL): ITEM_NONE skip removed"; exit 1; fi
echo "keyicon3 ok set_script clear, HID 19 reset, ITEM_NONE skip; 3 seeds FAIL"
