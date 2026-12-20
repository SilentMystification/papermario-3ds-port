#!/bin/sh
# REGIONKEY: region_key.sh gives the footer key of every decomp version (us pal jp ique), and an unknown name fails.
R=3ds/tools/region_key.sh
for p in us:US pal:PAL jp:JP ique:CN; do
    r=${p%%:*}; k=${p#*:}
    [ "$(sh $R $r)" = "$k" ] || { echo "regionkey FAIL: $r is not $k"; exit 1; }
done
sh $R xx >/dev/null 2>&1 && { echo "regionkey FAIL: unknown region accepted"; exit 1; }
echo "regionkey ok"
