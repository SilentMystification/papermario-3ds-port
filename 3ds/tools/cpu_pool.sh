#!/bin/sh
# CPUPOOL: one shared cap of CPU cores for every project job on this PC (docker host tests, docker builds, Azahar slots).
# PM_CPU_CAP cores (default: nproc, 16 here). A job takes N cores before it starts and frees them when it ends:
#   pc_take <N> [high|low]  waits until N cores are free (all or nothing), sets PC_HELD. One take per shell: a second call returns at once.
#                           CPUPRIO (BUILDCACHE): class high (builds, the default) and low (host tests, post-merge: build_slot.sh
#                           gives low to the hostslots pool). A low take waits while a high take waits (a marker wait.high.<pid>
#                           fresh within 60 s, its pid alive) and never holds more than PM_CPU_LOW_CAP cores (default PC_CAP/2).
#                           A high take is granted as soon as N cores are free.
#   pc_release     frees the cores this shell took (only the shell that took them removes them).
#   pc_wrap <script> <args>   re-runs the script once at low priority (systemd-run user scope with CPUWeight=20, then nice -n 19 and
#                             ionice -c 3; plain nice when systemd-run is missing). PM_PCWRAP marks the child: no second wrap.
# PC_DOCKER: the docker flags of every project container: --cpus PM_JOB_CPUS (default 4, max 4) and --cpu-shares 128
# (a weight of 1024 is the default: the desktop keeps the cores when both want them).
# Pool folder: PM_CPUPOOL_DIR (default <main folder>/build3ds/cpupool). One folder per core: cpu<k>.d with a pid file
# "<pid> <unix time> <lane> <class>". A holder that is gone frees its core (pc_reap). Self-checks: 3ds/tests/host.d/cpupool.sh
# and 3ds/tests/cpupool/run.sh (grant order, low cap, queue collapse).

PC_CAP=${PM_CPU_CAP:-$(nproc 2>/dev/null || echo 8)}
PC_LOW_CAP=${PM_CPU_LOW_CAP:-$((PC_CAP / 2))}
[ "$PC_LOW_CAP" -ge 1 ] 2>/dev/null || PC_LOW_CAP=1
PM_JOB_CPUS=${PM_JOB_CPUS:-4}
[ "$PM_JOB_CPUS" -gt 4 ] 2>/dev/null && PM_JOB_CPUS=4
PC_DOCKER="--cpus $PM_JOB_CPUS --cpu-shares 128"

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

# pc_high_waiting <dir>: 0 when a high take waits (a wait.high marker fresh within 60 s whose pid is alive).
pc_high_waiting() {
    for f in "$1"/wait.high.*; do
        [ -f "$f" ] || continue
        [ -n "$(find "$f" -mmin -1 2>/dev/null)" ] || continue
        kill -0 "${f##*.}" 2>/dev/null && return 0
    done
    return 1
}

# pc_low_held <dir>: the number of cores held by live low takes.
pc_low_held() {
    h=0
    for s in "$1"/cpu*.d; do
        [ -d "$s" ] || continue
        set -- $(cat "$s/pid" 2>/dev/null)
        [ "$4" = low ] && kill -0 "$1" 2>/dev/null && h=$((h + 1))
    done
    echo "$h"
}

pc_take() {
    n=${1:-$PM_JOB_CPUS}; cls=${2:-high}
    [ "$n" -gt "$PC_CAP" ] && n=$PC_CAP
    [ "$cls" = low ] && [ "$n" -gt "$PC_LOW_CAP" ] && n=$PC_LOW_CAP
    [ -n "${PC_HELD:-}" ] && [ "$PC_HELD_SHELL" = "${BASHPID:-$$}" ] && return 0
    dir=${PM_CPUPOOL_DIR:-$(cd "$(git rev-parse --git-common-dir)/.." && pwd)/build3ds/cpupool}
    mkdir -p "$dir" || return 1
    t0=$(date +%s); last=0
    while :; do
        blocked=0
        if [ "$cls" = high ]; then : > "$dir/wait.high.$$"
        elif pc_high_waiting "$dir"; then blocked=1
        elif [ "$(pc_low_held "$dir")" -ge "$PC_LOW_CAP" ]; then blocked=1; fi
        got=""; c=0; k=1
        while [ "$blocked" = 0 ] && [ "$k" -le "$PC_CAP" ] && [ "$c" -lt "$n" ]; do
            s="$dir/cpu$k.d"
            if [ -e "$s" ] && ! pc_reap "$s"; then k=$((k + 1)); continue; fi
            if mkdir "$s" 2>/dev/null; then
                printf '%s %s %s %s\n' "$$" "$(date +%s)" "${PM_LANE:-main}" "$cls" > "$s/pid"
                got="$got $s"; c=$((c + 1))
            fi
            k=$((k + 1))
        done
        if [ "$blocked" = 0 ] && [ "$c" -eq "$n" ]; then
            rm -f "$dir/wait.high.$$"
            PC_HELD=$got; PC_HELD_SHELL=${BASHPID:-$$}
            echo "cpupool: $n cores taken, class $cls ($c of $PC_CAP in the pool)" >&2
            return 0
        fi
        for s in $got; do rm -rf "$s"; done # all or nothing: a partial take never holds cores
        w=$(( $(date +%s) - t0 ))
        if [ $((w - last)) -ge 60 ]; then echo "cpupool: waiting for $n cores, class $cls (pool of $PC_CAP, $w s)" >&2; last=$w; fi
        sleep 2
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
