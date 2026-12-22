#!/bin/sh
# CPUPOOL self-test (PIPE3D, S5): the classes gate > build > test > audit, the low cap, the partial grant with -j and --cpus equal
# to the cores granted, the class default, the queue collapse, and the core wait of a build while 3 jobs run.
# Private pool folder (a temp dir). Run from the repo root: sh 3ds/tests/cpupool/run.sh
# Prints one line per check; exit 0 when all pass, else 1.
# Events, not sleeps (TESTSPEED1): a holder keeps its cores until the test writes its release file; the test waits for a
# waiting take's marker (wait.<class>.<pid> in the pool folder) or a core folder; the take retry step is PC_POLL (0.05 s here).
ROOT=$(pwd)
T=$(mktemp -d "${TMPDIR:-/tmp}/cpupool.XXXXXX") || exit 1
fail=0
ok() { echo "PASS $1"; }
bad() { echo "FAIL $1"; fail=1; }
export PM_CPU_CAP=4 PM_CPU_LOW_CAP=2 PM_CPUPOOL_DIR="$T/pool" PM_LANE=cpupool PC_POLL=0.05
P="$ROOT/3ds/tools/cpu_pool.sh"
export P
# hold.sh <cores> <class> <release file> [<grant file>]: a take (PM_JOB_MIN from the env), writes the grant file, holds until the release file.
cat > "$T/hold.sh" <<'HOLD'
#!/bin/sh
. "$P"
pc_take "$1" "$2" || exit 1
[ -n "$4" ] && date +%s.%N > "$4"
n=0; while [ ! -e "$3" ] && [ "$n" -lt 600 ]; do sleep 0.05; n=$((n+1)); done
HOLD
# waitf <file>: until the file exists (cap 30 s). waitm <class>: until a take of that class waits (cap 30 s).
waitf() { n=0; while [ ! -e "$1" ] && [ "$n" -lt 600 ]; do sleep 0.05; n=$((n+1)); done; }
waitm() { n=0; while ! ls "$T"/pool/wait."$1".* >/dev/null 2>&1 && [ "$n" -lt 600 ]; do sleep 0.05; n=$((n+1)); done; }

# A. a gate waiting for 3 cores blocks a build that could take 2 now (the higher class goes first).
sh "$T/hold.sh" 2 build "$T/relA" & HA=$!
waitf "$T/pool/cpu2.d"
sh "$T/hold.sh" 3 gate "$T/relG" "$T/G" & HG=$!
waitm gate
PM_JOB_MIN=2 sh "$T/hold.sh" 2 build "$T/relB" "$T/B" & HB=$!
waitm build
if [ -f "$T/B" ]; then bad "A a build was granted while a gate waits"; else ok "A a build waits while a higher gate waits"; fi
touch "$T/relA"; waitf "$T/G"
touch "$T/relG"; waitf "$T/B"
touch "$T/relB"
wait $HA $HG $HB
if [ -f "$T/G" ] && [ -f "$T/B" ] && [ "$(cat "$T/G")" \< "$(cat "$T/B")" ]; then ok "A the gate is granted before the build"; else bad "A grant order gate then build"; fi

# B. a partial grant: 2 of 4 cores are free, a build asks 4 with a minimum of 2: it gets 2, and -j and --cpus are 2.
rm -rf "$T/pool"
out=$(sh -c ". $P; PM_JOB_MIN=2; pc_take 4 build; echo J=\$PM_BUILD_JOBS C=\$PM_POOL_CORES; echo \"\$PC_DOCKER\"" 2>&1)
case "$out" in *"J=4 C=4"*"--cpus 4"*) ok "B a free pool grants the asked 4 cores: -j 4, --cpus 4" ;; *) bad "B full grant: $out" ;; esac
rm -rf "$T/pool"
sh "$T/hold.sh" 2 build "$T/relP" & HP=$!
waitf "$T/pool/cpu2.d"
out=$(sh -c ". $P; PM_JOB_MIN=2; pc_take 4 build; echo J=\$PM_BUILD_JOBS C=\$PM_POOL_CORES; echo \"\$PC_DOCKER\"" 2>&1)
case "$out" in *"J=2 C=2"*"--cpus 2"*) ok "B a partial grant of 2 of 4 gives -j 2 and --cpus 2" ;; *) bad "B partial grant: $out" ;; esac
touch "$T/relP"; wait $HP

# C. the low cap: test and audit together hold at most 2 cores (PM_CPU_LOW_CAP=2): a second test take waits.
rm -rf "$T/pool"
sh "$T/hold.sh" 2 test "$T/relLA" & LA=$!
waitf "$T/pool/cpu2.d"
sh "$T/hold.sh" 2 test "$T/relLB" "$T/T2" & LB=$!
waitm test
if [ -f "$T/T2" ]; then bad "C a test take granted above the low cap"; else ok "C the low cap holds the second test take"; fi
touch "$T/relLA"; waitf "$T/T2"
if [ -f "$T/T2" ]; then ok "C the second test take is granted after the first ends"; else bad "C second test take not granted"; fi
touch "$T/relLB"
wait $LA $LB

# D. an audit waits behind a waiting test (1 core is free, the audit could take it).
rm -rf "$T/pool"
sh "$T/hold.sh" 3 build "$T/relDA" & DA=$!
waitf "$T/pool/cpu3.d"
PM_JOB_MIN=2 sh "$T/hold.sh" 2 test "$T/relDT" "$T/TT" & DT=$!
waitm test
sh "$T/hold.sh" 1 audit "$T/relDU" "$T/AU" & DU=$!
waitm audit
if [ -f "$T/AU" ]; then bad "D an audit was granted while a test waits"; else ok "D an audit waits behind a waiting test"; fi
touch "$T/relDA"; waitf "$T/TT"
touch "$T/relDT"; waitf "$T/AU"
if [ -f "$T/TT" ] && [ -f "$T/AU" ] && [ "$(cat "$T/TT")" \< "$(cat "$T/AU")" ]; then ok "D the test is granted before the audit"; else bad "D order test then audit"; fi
touch "$T/relDU"
wait $DA $DT $DU

# E. the class default is build (the pid file names the class).
rm -rf "$T/pool"
sh -c ". $P; pc_take 1 >/dev/null 2>&1; cut -d' ' -f4 \"$T/pool/cpu1.d/pid\" > $T/cls"
if [ "$(cat "$T/cls" 2>/dev/null)" = build ]; then ok "E the default class is build"; else bad "E default class"; fi

# F. the core wait of a build while 3 jobs run: 3 jobs of 4 cores on a pool of 16, then a build asks 4 cores.
rm -rf "$T/pool"
export PM_CPU_CAP=16 PM_CPU_LOW_CAP=8
for j in 1 2 3; do sh "$T/hold.sh" 4 build "$T/relF" & done
n=0; while [ "$(ls "$T"/pool/cpu*.d/pid 2>/dev/null | wc -l)" -lt 12 ] && [ "$n" -lt 600 ]; do sleep 0.05; n=$((n+1)); done
t0=$(date +%s%N)
sh -c ". $P; pc_take 4 build" >/dev/null 2>&1
t1=$(date +%s%N)
w=$(( (t1 - t0) / 1000000 ))
echo "MEASURE build core wait with 3 jobs of 4 cores on 16: $w ms (target 30 s or less)"
if [ "$w" -le 30000 ]; then ok "F a build gets its cores within 30 s while 3 jobs run"; else bad "F core wait $w ms"; fi
touch "$T/relF"
wait
export PM_CPU_CAP=4 PM_CPU_LOW_CAP=2

rm -rf "$T"
[ "$fail" = 0 ] && echo "cpupool: all PASS" || echo "cpupool: FAILED"
exit $fail
