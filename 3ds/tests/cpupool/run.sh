#!/bin/sh
# CPUPOOL self-test (PIPE3D, S5): the classes gate > build > test > audit, the low cap, the partial grant with -j and --cpus equal
# to the cores granted, the class default, the queue collapse, and the core wait of a build while 3 jobs run.
# Private pool folder (a temp dir). Run from the repo root: sh 3ds/tests/cpupool/run.sh
# Prints one line per check; exit 0 when all pass, else 1.
ROOT=$(pwd)
T=$(mktemp -d "${TMPDIR:-/tmp}/cpupool.XXXXXX") || exit 1
fail=0
ok() { echo "PASS $1"; }
bad() { echo "FAIL $1"; fail=1; }
export PM_CPU_CAP=4 PM_CPU_LOW_CAP=2 PM_CPUPOOL_DIR="$T/pool" PM_LANE=cpupool
P="$ROOT/3ds/tools/cpu_pool.sh"

# A. a gate waiting for 3 cores blocks a build that could take 2 now (the higher class goes first).
sh -c ". $P; pc_take 2 build; sleep 4" & HA=$!
sleep 1
sh -c ". $P; pc_take 3 gate; date +%s.%N > $T/G; sleep 3" & HG=$!
sleep 1
sh -c ". $P; PM_JOB_MIN=2; pc_take 2 build; date +%s.%N > $T/B; sleep 1" & HB=$!
sleep 1
if [ -f "$T/B" ]; then bad "A a build was granted while a gate waits"; else ok "A a build waits while a higher gate waits"; fi
wait $HA $HG $HB
if [ -f "$T/G" ] && [ -f "$T/B" ] && [ "$(cat "$T/G")" \< "$(cat "$T/B")" ]; then ok "A the gate is granted before the build"; else bad "A grant order gate then build"; fi

# B. a partial grant: 2 of 4 cores are free, a build asks 4 with a minimum of 2: it gets 2, and -j and --cpus are 2.
rm -rf "$T/pool"
out=$(sh -c ". $P; PM_JOB_MIN=2; pc_take 4 build; echo J=\$PM_BUILD_JOBS C=\$PM_POOL_CORES; echo \"\$PC_DOCKER\"" 2>&1)
case "$out" in *"J=4 C=4"*"--cpus 4"*) ok "B a free pool grants the asked 4 cores: -j 4, --cpus 4" ;; *) bad "B full grant: $out" ;; esac
rm -rf "$T/pool"
sh -c ". $P; pc_take 2 build; sleep 3" & HP=$!
sleep 1
out=$(sh -c ". $P; PM_JOB_MIN=2; pc_take 4 build; echo J=\$PM_BUILD_JOBS C=\$PM_POOL_CORES; echo \"\$PC_DOCKER\"" 2>&1)
case "$out" in *"J=2 C=2"*"--cpus 2"*) ok "B a partial grant of 2 of 4 gives -j 2 and --cpus 2" ;; *) bad "B partial grant: $out" ;; esac
wait $HP

# C. the low cap: test and audit together hold at most 2 cores (PM_CPU_LOW_CAP=2): a second test take waits.
rm -rf "$T/pool"
sh -c ". $P; pc_take 2 test; sleep 4" & LA=$!
sleep 1
sh -c ". $P; pc_take 2 test; date +%s.%N > $T/T2; sleep 1" & LB=$!
sleep 2
if [ -f "$T/T2" ]; then bad "C a test take granted above the low cap"; else ok "C the low cap holds the second test take"; fi
wait $LA $LB
if [ -f "$T/T2" ]; then ok "C the second test take is granted after the first ends"; else bad "C second test take not granted"; fi

# D. an audit waits behind a waiting test (1 core is free, the audit could take it).
rm -rf "$T/pool"
sh -c ". $P; pc_take 3 build; sleep 4" & DA=$!
sleep 1
sh -c ". $P; PM_JOB_MIN=2; pc_take 2 test; date +%s.%N > $T/TT; sleep 2" & DT=$!
sleep 1
sh -c ". $P; pc_take 1 audit; date +%s.%N > $T/AU" & DU=$!
sleep 1
if [ -f "$T/AU" ]; then bad "D an audit was granted while a test waits"; else ok "D an audit waits behind a waiting test"; fi
wait $DA $DT $DU
if [ -f "$T/TT" ] && [ -f "$T/AU" ] && [ "$(cat "$T/TT")" \< "$(cat "$T/AU")" ]; then ok "D the test is granted before the audit"; else bad "D order test then audit"; fi

# E. the class default is build (the pid file names the class).
rm -rf "$T/pool"
sh -c ". $P; pc_take 1 >/dev/null 2>&1; cut -d' ' -f4 \"$T/pool/cpu1.d/pid\" > $T/cls"
if [ "$(cat "$T/cls" 2>/dev/null)" = build ]; then ok "E the default class is build"; else bad "E default class"; fi

# F. the core wait of a build while 3 jobs run: 3 jobs of 4 cores on a pool of 16, then a build asks 4 cores.
rm -rf "$T/pool"
export PM_CPU_CAP=16 PM_CPU_LOW_CAP=8
for j in 1 2 3; do sh -c ". $P; pc_take 4 build; sleep 6" & done
sleep 2
t0=$(date +%s)
sh -c ". $P; pc_take 4 build" >/dev/null 2>&1
w=$(( $(date +%s) - t0 ))
echo "MEASURE build core wait with 3 jobs of 4 cores on 16: $w s (target 30 s or less)"
if [ "$w" -le 30 ]; then ok "F a build gets its cores within 30 s while 3 jobs run"; else bad "F core wait $w s"; fi
wait
export PM_CPU_CAP=4 PM_CPU_LOW_CAP=2

# G. queue collapse: the newest and the full job stay; older plain jobs go (pm_queue_collapse.sh).
Q="$T/q"; mkdir -p "$Q"
printf 'aaa\n' > "$Q/1000.job"; printf 'bbb full\n' > "$Q/2000.job"; printf 'ccc\n' > "$Q/3000.job"; printf 'ddd\n' > "$Q/4000.job"
sh "$ROOT/3ds/tools/pm_queue_collapse.sh" "$Q" > /dev/null
left=$(ls "$Q"/*.job 2>/dev/null | xargs -n1 basename 2>/dev/null | tr '\n' ' ')
if [ "$left" = "2000.job 4000.job " ]; then ok "G collapse keeps the full job and the newest"; else bad "G collapse left: $left"; fi

rm -rf "$T"
[ "$fail" = 0 ] && echo "cpupool: all PASS" || echo "cpupool: FAILED"
exit $fail
