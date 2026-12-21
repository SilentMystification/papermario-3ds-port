#!/bin/sh
# HOSTTIER: fast
# TOOLDET: T3 grep (nd_host_test.sh) and the T2 cap loop condition (run_azahar.sh).
chk() { fail=0; grep -q "CACHECHECK FAIL" "$1" && { echo "FAIL: a CACHECHECK FAIL line" >> "$1"; fail=1; }; echo $fail; }
printf 'ok\nCACHECHECK FAIL x\n' > /tmp/tooldet_bad.log
printf 'ok\nCACHECHECK ok\n' > /tmp/tooldet_seed.log
b=$(chk /tmp/tooldet_bad.log); s=$(chk /tmp/tooldet_seed.log)
[ "$b" = 1 ] || { echo "tooldet FAIL: bad log gave $b, want 1"; exit 1; }
[ "$s" = 0 ] || { echo "tooldet FAIL: seed log gave $s, want 0"; exit 1; }
loopc() { now=$(date +%s); if [ "$1" != 0 ] && [ $((now - $1)) -ge "$2" ]; then echo break; else echo go; fi; }
g0=$(loopc 0 25); gn=$(loopc $(( $(date +%s) - 30 )) 25); gs=$(loopc $(( $(date +%s) - 10 )) 25)
[ "$g0" = go ] || { echo "tooldet FAIL: gs 0 gave $g0, want go"; exit 1; }
[ "$gn" = break ] || { echo "tooldet FAIL: gs now-30 gave $gn, want break"; exit 1; }
[ "$gs" = go ] || { echo "tooldet FAIL: gs now-10 gave $gs, want go"; exit 1; }
echo "tooldet ok: T3 bad 1 seed 0; T2 gs0 go, gs-30 break, gs-10 go"
