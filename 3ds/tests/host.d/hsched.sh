#!/bin/sh
# HOSTTIER: fast
# HSCHED: 3ds/tools/host_sched.py runs every unit when one unit fails. Seeded fault: unit bad.sh exits 3 first in the list.
# Pass: the 4 units all write .rc and .s, bad.sh has rc 3, the 3 good units have rc 0 and their marker files exist.
D=/tmp/hsched_t; rm -rf $D; mkdir -p $D/out
printf 'exit 3\n' > $D/bad.sh
for u in a b c; do printf 'echo %s > /tmp/hsched_t/mark_%s\n' $u $u > $D/$u.sh; done
printf '%s\n' $D/bad.sh $D/a.sh $D/b.sh $D/c.sh > $D/run.txt
: > $D/tok.txt
PM_HOST_JOBS=2 python3 3ds/tools/host_sched.py $D/run.txt $D/tok.txt $D/out > $D/sched.txt 2>&1
ran=0; for u in bad a b c; do [ -s $D/out/_tmp_hsched_t_$u.sh.rc ] && [ -s $D/out/_tmp_hsched_t_$u.sh.s ] && ran=$((ran + 1)); done
[ "$ran" = 4 ] || { echo "HSCHED FAIL: ran $ran of 4 units (a failing unit stopped the others)"; cat $D/sched.txt; exit 1; }
[ "$(cat $D/out/_tmp_hsched_t_bad.sh.rc)" = 3 ] || { echo "HSCHED FAIL: seeded unit rc is not 3"; exit 1; }
for u in a b c; do [ "$(cat $D/out/_tmp_hsched_t_$u.sh.rc)" = 0 ] && [ -s $D/mark_$u ] || { echo "HSCHED FAIL: good unit $u did not run"; exit 1; }; done
# PIPE10: a reader listed first (longest time) waits for its producer (HOSTSEL needs). The producer sleeps 1 s before its
# marker, so the reader starts first. Seeded fault: without the needs list the reader fails (no marker yet).
R=/tmp/hsched_n; rm -rf $R; mkdir -p $R/out
printf 'test -f /tmp/hsched_n/p_mark || exit 1\n' > $R/reader.sh
printf 'sleep 1; echo p > /tmp/hsched_n/p_mark\n' > $R/prod.sh
printf '%s\n' $R/reader.sh $R/prod.sh > $R/run.txt
: > $R/tok.txt
printf '%s\t%s\n' $R/reader.sh $R/prod.sh > $R/needs.txt
printf '%s 99\n' $R/reader.sh > $R/times.txt
PM_HOST_TIMES=$R/times.txt PM_HOST_JOBS=2 python3 3ds/tools/host_sched.py $R/run.txt $R/tok.txt $R/out $R/needs.txt > $R/sched.txt 2>&1
[ "$(cat $R/out/_tmp_hsched_n_reader.sh.rc)" = 0 ] || { echo "HSCHED FAIL: reader started before its producer (needs not honored)"; exit 1; }
[ "$(cat $R/out/_tmp_hsched_n_prod.sh.rc)" = 0 ] || { echo "HSCHED FAIL: producer rc"; exit 1; }
echo "hsched ok: ran 4 of 4 with one seeded failing unit"
