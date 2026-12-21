#!/bin/sh
# HOSTTIER: slow
# BEHAVFIX: overlay and map statics get their initial value at a load. The linker blocks come from the real generator.
set -e
T=/tmp/bf_ovl; rm -rf $T; mkdir -p $T/gen/3ds/tools $T/gen/3ds/ld $T/gen/3ds/src
cp 3ds/tools/gen_map_restore.py $T/gen/3ds/tools/
cp 3ds/map_restore.txt 3ds/ovl_restore.txt 3ds/maps.cmake 3ds/CMakeLists.txt $T/gen/3ds/
python3 $T/gen/3ds/tools/gen_map_restore.py > /dev/null
F="-m32 -w -fno-pie -fsigned-char -fno-strict-aliasing -ffunction-sections -fdata-sections -Dnullptr=NULL -DTARGET_3DS -DVERSION_US -DVERSION=us -DF3DEX_GBI_2 -D_LANGUAGE_C -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I 3ds/include -I 3ds/stub_include -I include -I src -I assets/us -I ver/us/build/include"
OBJS=""
for f in battle/move/jump/power_bounce battle/partner/goombario battle/partner_dma pause/pause_main pause/pause_tabs \
         world/area_jan/jan_02/main world/area_flo/flo_14/bubbles world/area_flo/flo_10/waterfx; do
    mkdir -p $T/obj/src/$(dirname $f)
    inc=""; case $f in pause/*) inc="-include common.h" ;; esac
    gcc $F $inc -Wa,-I. -c src/$f.c -o $T/obj/src/$f.o
    OBJS="$OBJS $T/obj/src/$f.o"
done
{ echo 'SECTIONS {'; sed 's/} : data/}/' $T/gen/3ds/ld/map_restore.ld; echo '} INSERT BEFORE .data;'
  echo 'SECTIONS { .bfbss : {'; sed 's/SORT_BY_NAME(\([^)]*\))/\1/' $T/gen/3ds/ld/map_restore_bss.ld; echo '} } INSERT BEFORE .bss;'; } > $T/blocks.ld
# the --defsym ranges of CMakeLists.txt that carry a tag
grep -q 'PM_OVL_DEFSYM pause ' 3ds/stub_include/ovl_tags.h
D="-Wl,--defsym,pause_ROM_START=__ov_pause_b0 -Wl,--defsym,pause_ROM_END=__ov_pause_b0"
sh 3ds/tools/hostlink.sh $F -static -no-pie -o $T/t 3ds/tools/nd_ovl_test.c 3ds/src/pm_ovl.c 3ds/src/pm_mapdata.c $T/gen/3ds/src/map_restore_table.c $OBJS \
    $D -Wl,--unresolved-symbols=ignore-all -Wl,-T,$T/blocks.ld
$T/t
grep -q -- '--defsym,${seg}_ROM_START=__ov_${seg}_b0' 3ds/CMakeLists.txt # an address inside the image: a number here stops the 3dsx load
