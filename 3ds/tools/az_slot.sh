#!/bin/sh
# AZSLOT: at most 3 Azahar instances (PM_AZ_SLOTS, max 3) run at once on this host. A slot is a flock on the file
# <AZSLOT_DIR>/slot<k>.lock (default /tmp/pm_azahar_slots, the same path for every worktree). The lock is held by the shell that
# took it; it is freed when that shell exits, however it exits (flock frees on process death). Sourced by 3ds/run_azahar.sh and
# by the host test 3ds/tests/azslot/run.sh:
#   azslot_take      waits for a free slot (status line on stderr every 30 s: "waiting for azahar slot"), sets AZ_SLOT (1..N)
#   azslot_release   frees the slot this shell took
#   azslot_fd <k>    the file descriptor of slot k (6 + k: 7, 8, 9; dash parses one-digit fds only)
# AZSLOT_DIR overrides the folder. The wait does not count toward any run cap: the caller starts its clock after azslot_take.

AZSLOT_DIR=${PM_AZSLOT_DIR:-/tmp/pm_azahar_slots}

azslot_n() {
    n=${PM_AZ_SLOTS:-3}
    [ "$n" -gt 3 ] 2>/dev/null && n=3
    [ "$n" -lt 1 ] 2>/dev/null && n=1
    echo "$n"
}

azslot_fd() { echo $((6 + $1)); } # dash takes one-digit fd numbers only: slots 1..3 are fd 7..9

azslot_take() {
    mkdir -p "$AZSLOT_DIR" || return 1
    AZ_SLOT_N=$(azslot_n)
    if [ "${PM_AZ_EXCL:-0}" = 1 ]; then # TOOLDET6: hold every slot lock, run on slot 1 (shots read a frozen buffer under load)
        k=1; waited=0
        while [ "$k" -le "$AZ_SLOT_N" ]; do
            fd=$(azslot_fd "$k"); eval "exec $fd>\"\$AZSLOT_DIR/slot$k.lock\"" || return 1
            if flock -n "$fd"; then k=$((k + 1)); continue; fi
            [ $((waited % 30)) -eq 0 ] && echo "waiting for all azahar slots (exclusive, slot $k busy, waited $waited s)" >&2
            sleep "${AZSLOT_POLL:-1}"; waited=$((waited + 1))
        done
        AZ_SLOT=1; AZ_EXCL=1; return 0
    fi
    # BASESLOT: PM_AZ_WANT_SLOT (a list's later start) asks for its first start's slot: that slot is waited for (900 s), then any slot.
    if [ -n "${PM_AZ_WANT_SLOT:-}" ] && [ "$PM_AZ_WANT_SLOT" -ge 1 ] 2>/dev/null && [ "$PM_AZ_WANT_SLOT" -le "$AZ_SLOT_N" ]; then
        want=$PM_AZ_WANT_SLOT; waited=0
        while :; do
            fd=$(azslot_fd "$want")
            eval "exec $fd>\"\$AZSLOT_DIR/slot$want.lock\"" || return 1
            if flock -n "$fd"; then AZ_SLOT=$want; return 0; fi
            eval "exec $fd>&-"
            if [ $((waited % 30)) -eq 0 ]; then echo "waiting for azahar slot $want (wanted by this run, waited $waited s)" >&2; fi
            if [ "$waited" -ge 900 ]; then break; fi
            sleep 1
            waited=$((waited + 1))
        done
    fi
    waited=0
    while :; do
        k=1
        while [ "$k" -le "$AZ_SLOT_N" ]; do
            fd=$(azslot_fd "$k")
            eval "exec $fd>\"\$AZSLOT_DIR/slot$k.lock\"" || return 1
            if flock -n "$fd"; then
                AZ_SLOT=$k
                return 0
            fi
            eval "exec $fd>&-"
            k=$((k + 1))
        done
        if [ $((waited % 30)) -eq 0 ]; then
            echo "waiting for azahar slot (all $AZ_SLOT_N busy, waited $waited s)" >&2
        fi
        sleep "${AZSLOT_POLL:-1}" # the retry step (the host test sets 0.05)
        waited=$((waited + 1))
    done
}

azslot_release() {
    type pc_release >/dev/null 2>&1 && pc_release # CPUPOOL: the cores of a slot (pc_take 2 in run_azahar.sh) go with it
    [ -n "${AZ_SLOT:-}" ] || return 0
    if [ "${AZ_EXCL:-0}" = 1 ]; then # TOOLDET6: an exclusive take holds every slot: close them all
        k=1
        while [ "$k" -le "$AZ_SLOT_N" ]; do eval "exec $(azslot_fd "$k")>&-"; k=$((k + 1)); done
        AZ_EXCL=0
        AZ_SLOT=""
        return 0
    fi
    eval "exec $(azslot_fd "$AZ_SLOT")>&-"
    AZ_SLOT=""
}

# TOOLDET10: azslot_reap: stops every process of slot AZ_SLOT (an Azahar or its launcher: each command line carries pm_slots/slot<k>/)
# and waits until none is left. TERM first, KILL after 10 s, refused after 15 s. The holder of the slot calls it before the slot's sdmc
# is copied or written, and before it releases the lock, so a slot is never shared with an Azahar of another run.
azslot_reap() {
    pat="${AZSLOT_PROC_DIR:-pm_slots}/slot${AZ_SLOT}/" # AZSLOT_PROC_DIR: the host test sets its own folder name, so it never matches a real slot
    n=0
    while pgrep -f "$pat" >/dev/null 2>&1; do
        [ "$n" -eq 0 ] && pkill -TERM -f "$pat" 2>/dev/null
        [ "$n" -eq 20 ] && pkill -KILL -f "$pat" 2>/dev/null
        [ "$n" -ge 30 ] && { echo "slot $AZ_SLOT: process still running after 15 s (pgrep $pat)"; return 1; }
        sleep 0.5; n=$((n + 1))
    done
    return 0
}
