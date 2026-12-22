#!/bin/sh
# PIPE3C: the inline unit of nd_host_test.sh (its own hostsel unit "inline"). nd_host_test.sh runs it in the host container
# under the read trace (RT_LOG=/tmp/rt/inline.log, RT_KINDS=1), so its reads and output make its key. Its /tmp inputs come from host_prep.sh.
# FAST1 INLPAR: the block is 25 jobs (3ds/tools/inline_jobs/*.sh). Each job builds and runs its own /tmp outputs and shares nothing
# with another job, so they run in parallel: width PM_INLINE_JOBS (default 8, the container cpus). A failed job fails the unit.
# Stage line: STAGE inline-jobs <s> (wall seconds of the jobs). Job output prints in name order.
t0=$(date +%s)
rm -rf /tmp/inl; mkdir -p /tmp/inl
ls 3ds/tools/inline_jobs/*.sh | xargs -P "${PM_INLINE_JOBS:-8}" -n 1 sh 3ds/tools/inline_job.sh
echo "STAGE inline-jobs $(( $(date +%s) - t0 )) s" >&2
fail=0
for f in /tmp/inl/*.out; do n=$(basename "$f" .out); cat "$f"; rc=$(cat /tmp/inl/$n.rc 2>/dev/null || echo 1)
    [ "$rc" = 0 ] || { echo "FAIL inline job $n (rc $rc)"; fail=1; }; done
exit $fail
