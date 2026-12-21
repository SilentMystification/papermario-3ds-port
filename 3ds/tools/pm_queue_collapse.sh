#!/bin/sh
# QCOLLAPSE (BUILDCACHE): the post-merge queue keeps only the newest queued commit. sh 3ds/tools/pm_queue_collapse.sh <queue dir>
# Each job file is "<commit> [full]" and its name is the time (ns), so the newest job is the last in name order. Every older job
# without the full flag is removed; a full job is kept (a --full request is not dropped). A pass on a newer commit covers its
# ancestors: the newest check runs the same checks, and a FAIL file is never touched here (postmerge_bg.sh removes it).
# Prints one line per removed job. Exit 0 (also when the folder is empty or missing).
Q=${1:?usage: sh 3ds/tools/pm_queue_collapse.sh <queue dir>}
[ -d "$Q" ] || exit 0
newest=$(ls "$Q"/*.job 2>/dev/null | sort | tail -n 1)
[ -n "$newest" ] || exit 0
for j in $(ls "$Q"/*.job 2>/dev/null | sort); do
    [ "$j" = "$newest" ] && continue
    case "$(cut -s -d' ' -f2 "$j")" in full) continue ;; esac
    echo "postmerge: queued $(cut -d' ' -f1 "$j" | cut -c1-9) dropped, a newer commit is queued"
    rm -f "$j"
done
exit 0
