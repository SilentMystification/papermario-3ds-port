#!/bin/sh
# HOSTTIER: fast
# REGIONKEY: region_key.sh gives the footer key of every decomp version (us pal jp ique), and an unknown name fails.
R=3ds/tools/region_key.sh
for p in us:US pal:PAL jp:JP ique:CN; do
    r=${p%%:*}; k=${p#*:}
    [ "$(sh $R $r)" = "$k" ] || { echo "regionkey FAIL: $r is not $k"; exit 1; }
done
sh $R xx >/dev/null 2>&1 && { echo "regionkey FAIL: unknown region accepted"; exit 1; }

# the header default and the CMake default are the US key (region_key.sh us)
us=$(sh $R us)
grep -q "^#define PM_REGION_STR \"$us\"\$" 3ds/include/pm_region.h || { echo "regionkey FAIL: pm_region.h default is not $us"; exit 1; }
grep -q "^set(PM_REGION_KEY \"$us\" CACHE STRING" 3ds/CMakeLists.txt || { echo "regionkey FAIL: CMakeLists default is not $us"; exit 1; }
echo "regionkey default ok"
echo "regionkey ok"
