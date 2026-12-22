#!/bin/sh
# CPUPOOL (PIPE3D, S5): one CPU pool for every project job on this PC (docker builds, gates, host tests, audit, Azahar slots).
# Size: PM_CPU_CAP cores (default nproc). One folder per core: cpu<k>.d, pid file "<pid> <unix time> <lane> <class>".
# A holder that is gone frees its core (pc_reap). Pool folder: PM_CPUPOOL_DIR (default <main folder>/build3ds/cpupool).
#
# pc_take [N] [class]   takes up to N cores (default PM_JOB_CPUS, 4) and sets PC_HELD. Classes, highest first:
#                       gate (4) > build (3, the default) > test (2) > audit (1). A take of class c waits while a fresh
#                       marker wait.<class>.<pid> of a HIGHER class has a live pid (a higher waiter blocks new grants).
#                       test and audit together hold at most PM_CPU_LOW_CAP cores (default cap/2).
#                       A take is granted when at least PM_JOB_MIN cores (default 4, or N when N is smaller) are free:
#                       it gets min(free, N) cores, all or nothing below PM_JOB_MIN.
#                       NO OVERLOAD: a grant sets the job's threads to its cores: PM_BUILD_JOBS and PM_GEN_JOBS (ninja -j and
#                       GCONV_JOBS, read by build.sh), PC_DOCKER (--cpus and --cpu-shares 128, read by every docker run),
#                       PM_POOL_CORES. One take per shell: a second call returns at once.
# pc_release            frees the cores this shell took (only the shell that took them removes them).
# pc_wrap <script> ..   runs the script once at low priority (audit only: systemd-run CPUWeight 20, nice 19, ionice idle).
# PC_DOCKER: the docker flags of every project container: --cpus PM_JOB_CPUS (the grant) and --cpu-shares 128.
# Self-checks: 3ds/tests/host.d/cpupool.sh and 3ds/tests/cpupool/run.sh (grant order, low cap, partial grant, class default,
# queue collapse, and the wait of a build while 3 jobs run).

PC_CAP=${PM_CPU_CAP:-$(nproc 2>/dev/null || echo 8)}
PC_LOW_CAP=${PM_CPU_LOW_CAP:-$((PC_CAP / 2))}
[ "$PC_LOW_CAP" -ge 1 ] 2>/dev/null || PC_LOW_CAP=1
PM_JOB_CPUS=${PM_JOB_CPUS:-4}
PC_DOCKER="--cpus $PM_JOB_CPUS --cpu-shares 128"

# pc_rank <class>: the priority of a class (gate 4, build 3, test 2, audit 1; an unknown class is build)
pc_rank() {
    case "$1" in gate) echo 4 ;; build) echo 3 ;; test) echo 2 ;; audit) echo 1 ;; *) echo 3 ;; esac
}

# pc_reap <core folder>: 0 when the core was freed (its holder is gone), 1 when it is held. Same rules as build_slot_reap.
pc_reap() {
    s=$1
    pl=$(cat "$s/pid" 2>/dev/null); p=${pl%% *}
    if [ -n "$p" ]; then
        kill -0 "$p" 2>/dev/null && return 1
    else
        m=$(date -r "$s" +%s 2>/dev/null || date +%s)
        [ $(( $(date +%s) - m )) -lt 30 ] && return 1
    fi
    lk="$s.reap"
    if ! mkdir "$lk" 2>/dev/null; then
        lm=$(date -r "$lk" +%s 2>/dev/null || date +%s)
        [ $(( $(date +%s) - lm )) -ge 30 ] && rm -rf "$lk"
        return 1
    fi
    [ "$(cat "$s/pid" 2>/dev/null)" = "$pl" ] && rm -rf "$s"
    rmdir "$lk" 2>/dev/null
    return 0
}

# pc_higher_waiting <dir> <rank>: 0 when a take of a higher class waits (fresh marker, live pid).
pc_higher_waiting() {
    for f in "$1"/wait.*; do
        [ -f "$f" ] || continue
        b=${f##*/wait.}; cl=${b%%.*}; wp=${b#*.}
        [ "$(pc_rank "$cl")" -gt "$2" ] || continue
        [ -n "$(find "$f" -mmin -1 2>/dev/null)" ] || continue
        kill -0 "$wp" 2>/dev/null && return 0
    done
    return 1
}

# pc_low_held <dir>: the number of cores held by live test and audit takes.
pc_low_held() {
    h=0
    for s in "$1"/cpu*.d; do
        [ -d "$s" ] || continue
        set -- $(cat "$s/pid" 2>/dev/null)
        case "$4" in test|audit) kill -0 "$1" 2>/dev/null && h=$((h + 1)) ;; esac
    done
    echo "$h"
}

pc_take() {
    n=${1:-$PM_JOB_CPUS}; cls=${2:-build}
    [ "$n" -gt "$PC_CAP" ] && n=$PC_CAP
    rank=$(pc_rank "$cls")
    case "$cls" in test|audit) low=1 ;; *) low=0 ;; esac
    min=${PM_JOB_MIN:-4}; [ "$min" -gt "$n" ] && min=$n
    [ -n "${PC_HELD:-}" ] && [ "$PC_HELD_SHELL" = "${BASHPID:-$$}" ] && return 0
    dir=${PM_CPUPOOL_DIR:-$(cd "$(git rev-parse --git-common-dir)/.." && pwd)/build3ds/cpupool}
    mkdir -p "$dir" || return 1
    t0=$(date +%s); last=0
    while :; do
        : > "$dir/wait.$cls.$$"
        want=$n; blocked=0
        pc_higher_waiting "$dir" "$rank" && blocked=1
        if [ "$low" = 1 ]; then
            room=$(( PC_LOW_CAP - $(pc_low_held "$dir") ))
            [ "$room" -lt "$want" ] && want=$room
            [ "$want" -lt "$min" ] && blocked=1
        fi
        got=""; c=0; k=1
        while [ "$blocked" = 0 ] && [ "$k" -le "$PC_CAP" ] && [ "$c" -lt "$want" ]; do
            s="$dir/cpu$k.d"
            if [ -e "$s" ] && ! pc_reap "$s"; then k=$((k + 1)); continue; fi
            if mkdir "$s" 2>/dev/null; then
                printf '%s %s %s %s\n' "$$" "$(date +%s)" "${PM_LANE:-main}" "$cls" > "$s/pid"
                got="$got $s"; c=$((c + 1))
            fi
            k=$((k + 1))
        done
        if [ "$blocked" = 0 ] && [ "$c" -ge "$min" ]; then
            rm -f "$dir/wait.$cls.$$"
            PC_HELD=$got; PC_HELD_SHELL=${BASHPID:-$$}
            PM_JOB_CPUS=$c; PM_BUILD_JOBS=$c; PM_GEN_JOBS=$c; PM_POOL_CORES=$c; export PM_JOB_CPUS PM_BUILD_JOBS PM_GEN_JOBS PM_POOL_CORES
            PC_DOCKER="--cpus $c --cpu-shares 128"
            echo "cpupool: $c cores granted, class $cls, asked $n ($c of $PC_CAP in the pool; -j $c)" >&2
            return 0
        fi
        for s in $got; do rm -rf "$s"; done # all or nothing below the minimum: a partial take never holds cores
        w=$(( $(date +%s) - t0 ))
        if [ $((w - last)) -ge 60 ]; then echo "cpupool: waiting for $min cores, class $cls (pool of $PC_CAP, $w s)" >&2; last=$w; fi
        sleep "${PC_POLL:-2}" # the retry step of a full pool (the host test sets 0.05)
    done
}

pc_release() {
    [ -n "${PC_HELD:-}" ] || return 0
    if [ "${PC_HELD_SHELL:-}" = "${BASHPID:-$$}" ]; then
        for s in $PC_HELD; do
            [ "$(cut -d' ' -f1 "$s/pid" 2>/dev/null)" = "$$" ] && rm -rf "$s"
        done
    fi
    PC_HELD=""; PC_HELD_SHELL=""
    return 0
}

pc_wrap() { # <script> <args>: runs the script again at low priority, once (exec: the same pid, cwd and env)
    [ -n "${PM_PCWRAP:-}" ] && return 0
    PM_PCWRAP=1; export PM_PCWRAP
    pfx="nice -n 19"
    command -v ionice >/dev/null 2>&1 && pfx="$pfx ionice -c 3"
    if command -v systemd-run >/dev/null 2>&1 && systemd-run --user --scope -q true >/dev/null 2>&1; then
        # shellcheck disable=SC2086
        exec systemd-run --user --scope -q -p CPUWeight=20 $pfx sh "$@"
    fi
    # shellcheck disable=SC2086
    exec $pfx sh "$@"
}
