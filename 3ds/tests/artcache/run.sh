#!/bin/sh
# PIPE9 artifact store test (3ds/tools/artifact_cache.sh): a fake build command counts its calls.
# Same tree twice: 1 call. Changed tree: 1 call more. Changed lane suffix or flags: a miss. Store keeps the newest 8 keys.
# Seeded fault (sh 3ds/tests/artcache/run.sh seed): the key ignores the tree; the same key text then hits a changed tree,
# and the test must fail there.
# Run from the repo root: sh 3ds/tests/artcache/run.sh [seed]. Prints "artcache: N PASS, M FAIL"; exit 1 on any FAIL.
ROOT=$(git rev-parse --show-toplevel 2>/dev/null) || ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
. "$ROOT/3ds/tools/artifact_cache.sh"
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
mkdir -p "$T/out" "$T/main"
CALLS="$T/calls"; : > "$CALLS"
pass=0; fail=0
check() { if [ "$2" = 0 ]; then pass=$((pass + 1)); else fail=$((fail + 1)); echo "artcache FAIL: $1"; fi; }
yes_no() { if [ "$1" = "$2" ]; then echo 0; else echo 1; fi; }
KEYFN=ac_key
[ "${1:-}" = seed ] && KEYFN=seed_key
seed_key() { ac_key "same tree" "$2"; } # the seeded fault: the tree is not in the key

# fake build: counts the call and writes the outputs (the content is the source text)
fake_build() { # <src text>
    echo x >> "$CALLS"
    printf '%s\n' "$1" > "$T/out/pm_3ds.3dsx"
    printf 'elf %s\n' "$1" > "$T/out/pm_3ds.elf"
    printf 'cia\n' > "$T/out/pm_3ds.cia"
}
calls() { wc -l < "$CALLS" | tr -d ' '; }
# one build request: lookup, else fake build and store. Prints HIT or MISS.
request() { # <tree> <keytext> <src text>
    k=$($KEYFN "$1" "$2")
    rm -f "$T/out/pm_3ds.3dsx"
    if ac_lookup "$T/main" "$k" "$T/out"; then echo HIT; return 0; fi
    fake_build "$3"
    ac_store "$T/main" "$k" "$T/out" pm_3ds.3dsx pm_3ds.elf pm_3ds.cia
    echo MISS
}

r1=$(request treeA "build A bn 1" "srcA"); check "first build is a miss" "$(yes_no "$r1" MISS)"
check "first build calls the build once" "$(yes_no "$(calls)" 1)"
r2=$(request treeA "build A bn 1" "srcA"); check "same tree is a hit" "$(yes_no "$r2" HIT)"
check "same tree calls the build still once" "$(yes_no "$(calls)" 1)"
printf 'srcA\n' > "$T/expect"; cmp -s "$T/out/pm_3ds.3dsx" "$T/expect"; check "hit copies the stored 3dsx bytes" $?

r3=$(request treeB "build B bn 1" "srcB"); check "changed tree is a miss" "$(yes_no "$r3" MISS)"
check "changed tree calls the build once more" "$(yes_no "$(calls)" 2)"
r4=$(request treeB "build B bn 1" "srcB"); check "changed tree again is a hit" "$(yes_no "$r4" HIT)"
check "changed tree again calls the build still twice" "$(yes_no "$(calls)" 2)"

# a changed source with the same key text must miss: the tree is part of the key
r5=$(request treeC "build B bn 1" "srcC"); check "tree changed, key text same: a miss" "$(yes_no "$r5" MISS)"
check "that miss calls the build a third time" "$(yes_no "$(calls)" 3)"

r6=$(request treeB "build B bn 1-lane" "srcB"); check "same tree, another lane suffix: a miss" "$(yes_no "$r6" MISS)"
[ "$(ac_key treeA "k1")" != "$(ac_key treeA "k2")" ]; check "key changes with the key text" $?
[ "$(ac_key treeA "k1")" != "$(ac_key treeB "k1")" ]; check "key changes with the tree" $?

# store keeps the newest 8 keys
n=0; while [ "$n" -lt 10 ]; do n=$((n + 1)); request "tree$n" "keep $n" "src$n" >/dev/null; done
kept=$(find "$T/main/build3ds/artifacts" -mindepth 1 -maxdepth 1 -type d ! -name '.tmp.*' | wc -l | tr -d ' ')
check "store keeps the newest 8 keys (kept $kept)" "$(yes_no "$kept" 8)"

echo "artcache: $pass PASS, $fail FAIL"
[ "$fail" = 0 ]
