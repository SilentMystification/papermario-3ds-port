#!/bin/sh
# HOSTTIER: fast
# PIPETEST cache rules (ws_PIPETEST items 5, 6; rule in docs/handoff/build_pipeline.md "Cache entries"): gencache.sh on a temp store.
# Stale entries are a miss and are removed: content differs from out.sha1, no key.txt (half written), a key text of another
# (older) tool version. GC: a busy entry is kept, the newest GENCACHE_KEEP are kept, a dead temp folder is removed, three
# parallel puts of one key leave one good entry. Prints "gencache_gc: N PASS, M FAIL"; exit 1 on a FAIL.
# TESTFIX: the unit stores its own entries with gc_put, which writes nothing under PM_CACHE=off (a cold run): the cache is on.
PM_CACHE=on; export PM_CACHE
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
G="$(pwd)/3ds/tools/gencache.sh"
export GENCACHE_DIR="$T/gc"
export GENCACHE_KEEP=12
pass=0; fails=0
ck() { if [ "$2" = 0 ]; then pass=$((pass + 1)); echo "PASS $1"; else fails=$((fails + 1)); echo "FAIL $1"; fi; }
gcr() { ( . "$G"; "$@" ); }
printf 'payload-1\n' > "$T/a.txt"

# stale entries: each one is a miss (rc 1) and its folder is removed
gcr gc_put g K1 a.txt:"$T/a.txt"; d1=$(gcr gc_dir g K1)
printf 'corrupt\n' > "$d1/a.txt"
gcr gc_get g K1 a.txt:"$T/o1.txt" 2>/dev/null; r=$?
[ "$r" = 1 ] && [ ! -d "$d1" ]; ck "stale: a content hash that differs from out.sha1 is a miss, removed" $?

gcr gc_put g K2 a.txt:"$T/a.txt"; d2=$(gcr gc_dir g K2)
rm -f "$d2/key.txt"
gcr gc_get g K2 a.txt:"$T/o2.txt" 2>/dev/null; r=$?
[ "$r" = 1 ] && [ ! -d "$d2" ]; ck "stale: a half-written entry (no key.txt, the done marker) is a miss, removed" $?

gcr gc_put g K3 a.txt:"$T/a.txt"; d3=$(gcr gc_dir g K3)
printf 'key of an older tool version\n' > "$d3/key.txt"
gcr gc_get g K3 a.txt:"$T/o3.txt" 2>/dev/null; r=$?
[ "$r" = 1 ] && [ ! -d "$d3" ]; ck "stale: an entry of an older tool version (another key text) is a miss, removed" $?

gcr gc_put g K4 a.txt:"$T/a.txt"
gcr gc_get g K4 a.txt:"$T/o4.txt"; r=$?
[ "$r" = 0 ] && cmp -s "$T/a.txt" "$T/o4.txt"; ck "stale: a valid entry is a hit with the stored bytes" $?

# GC: busy kept, newest KEEP kept, dead temp folder removed
export GENCACHE_KEEP=12
for k in B1 B2 B3; do gcr gc_put h "$k" a.txt:"$T/a.txt"; done
db1=$(gcr gc_dir h B1); db2=$(gcr gc_dir h B2); db3=$(gcr gc_dir h B3)
: > "$db1/busy"
touch -d "5 hours ago" "$db1"; touch -d "4 hours ago" "$db2"; touch -d "3 hours ago" "$db3"
export GENCACHE_KEEP=1
gcr gc_trim h
[ -d "$db1" ] && [ ! -d "$db2" ] && [ -d "$db3" ]; ck "gc: a busy entry is kept, the older one is removed, the newest KEEP is kept" $?
mkdir -p "$GENCACHE_DIR/h/zz.tmp.999" && touch -d "2 days ago" "$GENCACHE_DIR/h/zz.tmp.999"
gcr gc_trim h
[ ! -d "$GENCACHE_DIR/h/zz.tmp.999" ]; ck "gc: a dead temp folder (a run that died) is removed" $?
export GENCACHE_KEEP=12

# three parallel puts of one key: one good entry, no temp folder left
for i in 1 2 3; do ( gcr gc_put p KP a.txt:"$T/a.txt" ) & done
wait
dp=$(gcr gc_dir p KP)
gcr gc_ok "$dp" KP; r=$?
n=$(ls "$GENCACHE_DIR/p" | grep -c 'tmp')
[ "$r" = 0 ] && [ "$n" = 0 ]; ck "gc: three parallel puts of one key leave one good entry and no temp folder" $?

echo "gencache_gc: $pass PASS, $fails FAIL"
[ "$fails" -eq 0 ] || exit 1
exit 0
