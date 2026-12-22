#!/bin/sh
# HOSTTIER: fast
# FAST1 SCOPE: every tool or test path that the pipeline and kitguard tests name is in merge_row.sh TOOLS_RE (a change there runs the
# tests stage of the gate). Seeded faults: a host.d unit path must stay out of scope, a tool path must be in.
set -u
re=$(sed -n "s/^TOOLS_RE='\(.*\)'\$/\1/p" 3ds/tools/merge_row.sh)
[ -n "$re" ] || { echo "scopecover FAIL: no TOOLS_RE line in merge_row.sh"; exit 1; }
grep -q 'grep -Eq "\$TOOLS_RE"' 3ds/tools/merge_row.sh || { echo "scopecover FAIL: merge_row.sh does not use TOOLS_RE"; exit 1; }
names=$(grep -ohE '3ds/tools/[A-Za-z0-9_./-]*|3ds/tests/[A-Za-z0-9_./-]*' 3ds/tests/pipeline/*.sh 3ds/tests/pipetest/*.sh 3ds/tests/lib/*.sh 3ds/tests/kitguard/*.sh 3ds/tests/artcache/*.sh 3ds/tests/cachekey/*.sh 3ds/tests/buildcount/*.sh 3ds/tests/fixcheck.sh 2>/dev/null | sed 's/[.]$//;s/\/$//' | LC_ALL=C sort -u)
fail=0; n=0
for p in $names; do
    if [ -d "$p" ]; then q="$p/"; elif [ -f "$p" ]; then q="$p"; else continue; fi
    n=$((n + 1))
    printf '%s\n' "$q" | grep -Eq "$re" || { echo "scopecover FAIL: $q is named by a pipeline or kitguard test and is outside TOOLS_RE"; fail=1; }
done
[ "$n" -gt 0 ] || { echo "scopecover FAIL: no named path found"; fail=1; }
printf '%s\n' 3ds/tests/host.d/gtin.sh | grep -Eq "$re" && { echo "scopecover FAIL: a host.d unit is in scope"; fail=1; }
printf '%s\n' 3ds/tools/merge_row.sh | grep -Eq "$re" || { echo "scopecover FAIL: a tool is out of scope"; fail=1; }
[ "$fail" = 0 ] && echo "scopecover ok: $n named paths in scope"
exit $fail
