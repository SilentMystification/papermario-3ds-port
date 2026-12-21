#!/bin/sh
# HOSTTIER: fast
# TOOLDET4 E1a: azcfg_det.sh (3ds/tools) sets async_fs_operations=false and deterministic_async_operations=false for a run.
# The pinned qt-config.ini gives exit 0 and the 4 lines. A copy without the async_fs_operations lines gives exit 8 (seeded fault).
# run_azahar.sh must call it.
N=/tmp/azcfg_det; rm -rf $N; mkdir -p $N
fail=0
cp 3ds/tools/azahar/qt-config.ini $N/ok.ini || { echo "azcfg_det FAIL copy"; exit 1; }
sh 3ds/tools/azcfg_det.sh $N/ok.ini || { echo "azcfg_det FAIL exit on pinned copy"; fail=1; }
n=$(grep -c -e '^async_fs_operations=false$' -e '^async_fs_operations\\default=false$' -e '^deterministic_async_operations=false$' -e '^deterministic_async_operations\\default=false$' $N/ok.ini)
[ "$n" = 4 ] || { echo "azcfg_det FAIL lines $n"; fail=1; }
grep -v '^async_fs_operations' 3ds/tools/azahar/qt-config.ini > $N/bad.ini
sh 3ds/tools/azcfg_det.sh $N/bad.ini >/dev/null 2>&1; rc=$?
[ "$rc" = 8 ] || { echo "azcfg_det FAIL seeded fault rc $rc"; fail=1; }
grep -q 'azcfg_det.sh' 3ds/run_azahar.sh || { echo "azcfg_det FAIL run_azahar.sh does not call it"; fail=1; }
[ "$fail" = 0 ] || exit 1
echo "azcfg_det ok"
