#!/bin/sh
# CPUPRIO self-test (BUILDCACHE): grant order of the core pool, the low cap, the default class, and the post-merge queue collapse.
# Private pool folder (a temp dir), PM_CPU_CAP=4, PM_CPU_LOW_CAP=2. Run from the repo root: sh 3ds/tests/cpupool/run.sh
# Prints one line per check; exit 0 when all pass, else 1.
ROOT=$(pwd)
T=$(mktemp -d "${TMPDIR:-/tmp}/cpuprio.XXXXXX") || exit 1
fail=0
ok() { echo "PASS $1"; }
bad() { echo "FAIL $1"; fail=1; }
export PM_CPU_CAP=4 PM_CPU_LOW_CAP=2 PM_CPUPOOL_DIR="$T/pool" PM_LANE=cpuprio

# A. grant order: a high waiter (needs 3, 2 free) blocks a low take (needs 2, 2 free) until the high is granted.
sh -c ". $ROOT/3ds/tools/cpu_pool.sh; pc_take 2 high; sleep 4" & HA=$!
sleep 1
sh -c ". $ROOT/3ds/tools/cpu_pool.sh; pc_take 3 high; date +%s.%N > $T/B; sleep 3" & HB=$!
sh -c ". $ROOT/3ds/tools/cpu_pool.sh; pc_take 2 low; date +%s.%N > $T/C" & HC=$!
sleep 2
if [ -f "$T/C" ]; then bad "A low take granted while a high take waits"; else ok "A low take waits while a high take waits"; fi
wait $HA
wait $HB $HC
if [ -f "$T/B" ]; then ok "A high take granted when 3 cores are free"; else bad "A high take not granted"; fi
if [ -f "$T/B" ] && [ -f "$T/C" ] && [ "$(cat "$T/B")" \< "$(cat "$T/C")" ]; then ok "A high grant comes before the low grant"; else bad "A grant order"; fi

# B. low cap: 2 low cores held (cap 2): a third low take waits; a low take of 3 is clamped to the cap (2).
rm -rf "$T/pool"
sh -c ". $ROOT/3ds/tools/cpu_pool.sh; pc_take 2 low; sleep 4" & LA=$!
sleep 1
sh -c ". $ROOT/3ds/tools/cpu_pool.sh; pc_take 2 low; date +%s.%N > $T/L2" & LB=$!
sleep 2
if [ -f "$T/L2" ]; then bad "B second low take granted above the low cap"; else ok "B low cap holds the second low take"; fi
wait $LA; wait $LB
if [ -f "$T/L2" ]; then ok "B low take granted when the first low holder ends"; else bad "B low take not granted after release"; fi
out=$(sh -c ". $ROOT/3ds/tools/cpu_pool.sh; pc_take 3 low; echo clamp-ok" 2>&1)
case "$out" in *"2 cores taken, class low"*) ok "B a low take of 3 is clamped to the low cap" ;; *) bad "B clamp: $out" ;; esac

# C. default class: a take without a class is high (the pid file names the class).
rm -rf "$T/pool"
sh -c ". $ROOT/3ds/tools/cpu_pool.sh; pc_take 1 >/dev/null 2>&1; cut -d' ' -f4 \"$T/pool/cpu1.d/pid\" > $T/cls" 2>/dev/null
if [ "$(cat "$T/cls" 2>/dev/null)" = high ]; then ok "C default class is high"; else bad "C default class"; fi

# D. queue collapse: the newest and the full job stay; older plain jobs go.
Q="$T/q"; mkdir -p "$Q"
printf 'aaa\n' > "$Q/1000.job"; printf 'bbb full\n' > "$Q/2000.job"; printf 'ccc\n' > "$Q/3000.job"; printf 'ddd\n' > "$Q/4000.job"
sh "$ROOT/3ds/tools/pm_queue_collapse.sh" "$Q" > /dev/null
left=$(ls "$Q"/*.job 2>/dev/null | xargs -n1 basename 2>/dev/null | tr '\n' ' ')
if [ "$left" = "2000.job 4000.job " ]; then ok "D collapse keeps the full job and the newest"; else bad "D collapse left: $left"; fi
rm -rf "$T"
[ "$fail" = 0 ] && echo "cpuprio: all PASS" || echo "cpuprio: FAILED"
exit $fail
