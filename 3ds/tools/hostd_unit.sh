#!/bin/sh
# PIPETEST host.d unit runner (the container loop of nd_host_test.sh calls it; 3ds/tests/pipeline/run.sh tests it on the host shell).
#   sh 3ds/tools/hostd_unit.sh run <unit> <folder> <name>   runs one unit: <folder>/<name>.log (its output), .rc (its exit code;
#        124 when the cap HOSTD_CAP, seconds, default 600, stops it), .s (seconds). .rc is written even when the unit exits at
#        its first guard (a set -e here would skip it: the old form of this loop).
#   sh 3ds/tools/hostd_unit.sh report <folder> <list>        prints each unit's section (<folder>/<name>.sec) and one line
#        "host.d FAILED: <unit> (rc <n>|missing)" for each unit whose .rc is not 0 or is missing. No cp, no error text.
#        Exit 1 when a unit failed, else 0.
mode=${1:?usage: hostd_unit.sh run <unit> <folder> <name> | report <folder> <list>}
case "$mode" in
run)
    t=${2:?unit}; hd=${3:?folder}; n=${4:?name}; cap=${HOSTD_CAP:-600}
    s=$(date +%s)
    ur=0
    # The trace shim is set only inside this subshell: date, echo and the runner's own steps run without it, so a missing shim
    # (the pipeline fixture runs this script on the host) prints nothing outside the unit log.
    ( export LD_PRELOAD='/tmp/rt/$PLATFORM/rt.so' # literal: the dynamic loader expands $PLATFORM (x86_64, i386)
      export RT_LOG="/tmp/rt/$n.log" RT_ROOT=/work/ RT_ROOT2=/tmp/gconv/ RT_KINDS=1 # RT_KINDS: folder reads and failed probes are keys too (PIPE3C)
      exec timeout "$cap" sh "$t" < /dev/null > "$hd/$n.log" 2>&1 ) || ur=$?
    echo "$ur" > "$hd/$n.rc"
    echo $(( $(date +%s) - s )) > "$hd/$n.s"
    exit 0 ;;
report)
    hd=${2:?folder}; list=${3:?list}; fails=0
    while read -r t; do
        [ -n "$t" ] || continue
        n=$(echo "$t" | tr / _)
        { echo "host.d: $t"; cat "$hd/$n.log" 2>/dev/null; echo "HOSTD $t $(cat "$hd/$n.s" 2>/dev/null) s"; } > "$hd/$n.sec"
        cat "$hd/$n.sec"
        r=$(cat "$hd/$n.rc" 2>/dev/null)
        if [ "$r" != 0 ]; then echo "host.d FAILED: $t (rc ${r:-missing})"; fails=1; fi
    done < "$list"
    exit $fails ;;
verdict)
    # UNITFAIL: the container's exit status. Exit 1 when a unit of <list> has no rc 0 in <folder>, or the inline block's rc
    # file (<inline rc>, missing = 0) is not 0. nd_host_test.sh ends its container with this (a PASS never follows a failed unit).
    hd=${2:?folder}; list=${3:?list}; inl=${4:-}; fails=0
    while read -r t; do
        [ -n "$t" ] || continue
        n=$(echo "$t" | tr / _)
        r=$(cat "$hd/$n.rc" 2>/dev/null)
        [ "$r" = 0 ] || { echo "HOST VERDICT: unit $t rc ${r:-missing}"; fails=1; }
    done < "$list"
    if [ -n "$inl" ] && [ "$(cat "$inl" 2>/dev/null || echo 0)" != 0 ]; then echo "HOST VERDICT: inline block rc $(cat "$inl")"; fails=1; fi
    [ "$fails" = 0 ] || echo "HOST VERDICT FAIL"
    exit $fails ;;
logfail)
    # UNITFAIL: exit 1 when a log (<file>) holds a "host.d FAILED" line (report output, or a replayed hit's stored output).
    grep -q "^host.d FAILED: " "${2:?log}" && exit 1
    exit 0 ;;
*) echo "usage: hostd_unit.sh run <unit> <folder> <name> | report <folder> <list> | verdict <folder> <list> [inline rc] | logfail <log>" >&2; exit 2 ;;
esac
