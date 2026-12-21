#!/bin/sh
# push_variant.sh <ip> <full|lite> [n3ds|o3ds]: build one variant, package it, install its CIA on the console, and for lite push the data folder.
#   variant name = <full|lite>-<n3ds|o3ds> (package.sh): full = PM_NOASSET=0, lite = PM_NOASSET=1; PM_HEADER = n3ds (default) or o3ds.
#   lite: after the install, push_data.py sends the stale unpacked items (sdmc:/3ds/PaperMario/data/). full: no data step.
#   Only one variant of one header mode is installed at a time (the same title id, the build number is the title version).
# Output: one line "push_variant: <variant> cia <bytes> bytes, items pushed <n>" on success; exit 1 on any failed step.
# Test seams (host test only): PV_BUILD, PV_PACKAGE, PV_DEVLINK, PV_PUSHDATA, PV_PKG replace the commands (default below).
set -u
cd "$(dirname "$0")/../.." || exit 2
[ $# -ge 2 ] || { echo "usage: push_variant.sh <ip> <full|lite> [n3ds|o3ds]" >&2; exit 2; }
IP=$1; LV=$2; HD=${3:-n3ds}
case "$LV" in full) NA=0 ;; lite) NA=1 ;; *) echo "push_variant: variant must be full or lite (got $LV)" >&2; exit 2 ;; esac
case "$HD" in n3ds|o3ds) ;; *) echo "push_variant: header must be n3ds or o3ds (got $HD)" >&2; exit 2 ;; esac
V=$LV-$HD
ROM=${PV_ROM:-ver/us/baserom.z64}
export PM_ROW=${PM_ROW:-ASSETS10} PM_LANE=${PM_LANE:-ASSETS10}
PV_BUILD=${PV_BUILD:-sh 3ds/build.sh}
PV_PACKAGE=${PV_PACKAGE:-sh 3ds/package.sh}
PV_DEVLINK=${PV_DEVLINK:-python3 3ds/tools/devlink.py}
PV_PUSHDATA=${PV_PUSHDATA:-python3 3ds/tools/push_data.py}

PM_HEADER=$HD PM_NOASSET=$NA $PV_BUILD || { echo "push_variant: build $V failed" >&2; exit 1; }
$PV_PACKAGE "$V" || { echo "push_variant: package $V failed" >&2; exit 1; }
CIA=${PV_PKG:-build3ds/out/pkg}/$V/sd/cia/pm_3ds.cia
[ -f "$CIA" ] || { echo "push_variant: no $CIA" >&2; exit 1; }
$PV_DEVLINK "$IP" push "$CIA" || { echo "push_variant: install of $V failed" >&2; exit 1; }
N=0
if [ "$LV" = lite ]; then
    OUT=$($PV_PUSHDATA "$IP" --rom "$ROM") || { echo "$OUT" >&2; echo "push_variant: data push failed" >&2; exit 1; }
    echo "$OUT"
    N=$(echo "$OUT" | sed -n 's/^push_data: pushed \([0-9]*\),.*/\1/p')
    [ -n "$N" ] || { echo "push_variant: no push_data summary" >&2; exit 1; }
fi
echo "push_variant: $V cia $(wc -c < "$CIA") bytes, items pushed $N"
