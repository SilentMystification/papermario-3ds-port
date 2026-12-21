#!/bin/sh
# HOSTTIER: fast
# CPUPOOL: pc_take and pc_release of 3ds/tools/cpu_pool.sh on a private pool (PM_CPUPOOL_DIR in /tmp): 2 of 2 cores taken, released,
# and a core of a dead holder (pid 999999) is freed by the next take.
D=/tmp/cpupool_t; rm -rf $D; mkdir -p $D
export PM_CPUPOOL_DIR=$D PM_CPU_CAP=2 PM_LANE=t
. 3ds/tools/cpu_pool.sh
pc_take 2 || { echo "cpupool FAIL take"; exit 1; }
[ -d $D/cpu1.d ] && [ -d $D/cpu2.d ] || { echo "cpupool FAIL: two cores not held"; exit 1; }
pc_release
[ -d $D/cpu1.d ] && { echo "cpupool FAIL: release kept a core"; exit 1; }
mkdir -p $D/cpu1.d; echo "999999 0 t" > $D/cpu1.d/pid
pc_take 2 || { echo "cpupool FAIL: dead holder not reaped"; exit 1; }
pc_release
rm -rf $D
echo "cpupool ok"
