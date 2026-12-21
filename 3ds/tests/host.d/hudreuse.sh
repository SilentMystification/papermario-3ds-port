#!/bin/sh
# HOSTTIER: fast
# HUDREUSE: hud_element_set_script on a reused element clears the script-owned format and size flags (FMT_CI4, FMT_IA8,
# CUSTOM_SIZE, MEMOFFSET). Prints "hudreuse ok 10/10". Seeded fault: the reset line removed from a copy of src/hud_element.c
# must give a FAIL line. Unresolved symbols are ignored at link: the scripts used here reach no cache or ROM call.
F="-m32 -Wall -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -I src"
LK="-no-pie -Wl,--unresolved-symbols=ignore-all -lm"
mkdir -p /tmp/hudreuse_seed
sed '/HUD_ELEMENT_FLAG_FMT_CI4 | HUD_ELEMENT_FLAG_FMT_IA8 | HUD_ELEMENT_FLAG_CUSTOM_SIZE/d' src/hud_element.c > /tmp/hudreuse_seed/hud_element.c
sh 3ds/tools/hostlink.sh $F -o /tmp/hudreuse_seed/t 3ds/tools/hud_reuse_test.c /tmp/hudreuse_seed/hud_element.c $LK || exit 1
got=$(/tmp/hudreuse_seed/t)
case "$got" in *"hudreuse FAIL"*) ;; *) echo "hudreuse seed FAIL: got [$got]"; exit 1 ;; esac
sh 3ds/tools/hostlink.sh $F -o /tmp/hudreuse_t 3ds/tools/hud_reuse_test.c src/hud_element.c $LK || exit 1
/tmp/hudreuse_t || exit 1
