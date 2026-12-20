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
    if [ -f "/tmp/rt/${PLATFORM:-}/rt.so" ]; then export LD_PRELOAD="/tmp/rt/${PLATFORM:-}/rt.so"; fi # the same path as before (PLATFORM is unset: /tmp/rt//rt.so)
    export RT_LOG="/tmp/rt/$n.log" RT_ROOT=/work/ RT_ROOT2=/tmp/gconv/
    ur=0
    timeout "$cap" sh "$t" < /dev/null > "$hd/$n.log" 2>&1 || ur=$?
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
*) echo "usage: hostd_unit.sh run <unit> <folder> <name> | report <folder> <list>" >&2; exit 2 ;;
esac
