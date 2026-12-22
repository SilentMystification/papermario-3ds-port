#!/bin/sh
# FAST1 INLPAR: runs one job of the inline unit (3ds/tools/inline_jobs/<name>.sh) and records it: /tmp/inl/<name>.out (its
# output), .rc (its exit code), .s (its seconds). host_inline.sh starts these in parallel (xargs -P) and prints them in name order.
n=$(basename "$1" .sh); mkdir -p /tmp/inl
s=$(date +%s)
sh "$1" > /tmp/inl/$n.out 2>&1; echo $? > /tmp/inl/$n.rc
echo $(( $(date +%s) - s )) > /tmp/inl/$n.s
exit 0
