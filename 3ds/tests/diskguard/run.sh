#!/bin/sh
# DISKGC host test: 3ds/tools/disk_guard.sh against a temp git tree (main, one merged worktree, one unmerged worktree) with fake
# lane, out, azt, builds and basebin entries. The free reading is fixed with --free-gb. Prints "diskguard test: ok" or
# "diskguard test: FAIL <check>".
set -e
cd "$(dirname "$0")/../../.."
ROOT=$(pwd)
G="$ROOT/3ds/tools/disk_guard.sh"
T="$ROOT/build3ds/out/diskguard_test"
fail() { echo "diskguard test: FAIL $1"; exit 1; }
gitc() { git -c user.name=t -c user.email=t@t -c init.defaultBranch=main "$@"; }

# make_tree: a fresh main folder with the fake entries. Old entries are touched 3 days back.
make_tree() {
    rm -rf "$T"; mkdir -p "$T/main"; M="$T/main"
    cd "$M"
    gitc init -q -b main . && echo a > f.txt && gitc add f.txt && gitc commit -q -m base
    mkdir -p build3ds/wt
    gitc worktree add -q -b MERGEDW build3ds/wt/MERGEDW main
    gitc worktree add -q -b OPENW build3ds/wt/OPENW main
    echo b > build3ds/wt/OPENW/g.txt && gitc -C build3ds/wt/OPENW add g.txt && gitc -C build3ds/wt/OPENW commit -q -m open
    # main folder lanes: lane-main and lane-OLD are old, lane-NEW is fresh
    for l in build3ds/lane-main build3ds/lane-OLD; do mkdir -p "$l"; echo x > "$l/o.bin"; done
    mkdir -p build3ds/lane-NEW; echo x > build3ds/lane-NEW/o.bin
    # worktree lanes and out: merged worktree old, unmerged worktree old
    for w in MERGEDW OPENW; do
        mkdir -p build3ds/wt/$w/build3ds/lane-$w build3ds/wt/$w/build3ds/out/hk_old build3ds/wt/$w/build3ds/out/hk_new
        echo x > build3ds/wt/$w/build3ds/lane-$w/o.bin; echo x > build3ds/wt/$w/build3ds/out/hk_old/h.bin
        echo x > build3ds/wt/$w/build3ds/out/hk_new/h.bin
    done
    # azt: a shot folder old, one fresh
    mkdir -p build3ds/azt/shots/oldrow build3ds/azt/shots/newrow; echo x > build3ds/azt/shots/oldrow/s.txt; echo x > build3ds/azt/shots/newrow/s.txt
    # archived builds: 7 builds (stem), build 1 newest
    mkdir -p 3ds/logs/builds
    k=1; while [ $k -le 7 ]; do
        echo x > 3ds/logs/builds/pm_3ds_$k.3dsx; echo x > 3ds/logs/builds/pm_3ds_$k.elf
        touch -d "$k hours ago" 3ds/logs/builds/pm_3ds_$k.3dsx 3ds/logs/builds/pm_3ds_$k.elf
        k=$((k + 1))
    done
    # basebin: 8 entries, base 8 is the oldest; runs.jsonl names base 7 (not in the newest 6)
    mkdir -p build3ds/basebin build3ds/basecache 3ds/logs/perf
    k=1; while [ $k -le 8 ]; do
        mkdir -p build3ds/basebin/b$k; echo x > build3ds/basebin/b$k/f.bin
        touch -d "$k hours ago" build3ds/basebin/b$k build3ds/basebin/b$k/f.bin
        k=$((k + 1))
    done
    mkdir -p build3ds/store; echo '{"commit": "b7"}' > build3ds/store/runs.jsonl # PIPE4 B: the store, not a tracked file
    # everything old by 3 days, except the fresh entries
    for e in build3ds/lane-main build3ds/lane-OLD build3ds/wt/MERGEDW/build3ds/lane-MERGEDW build3ds/wt/MERGEDW/build3ds/out/hk_old \
        build3ds/wt/OPENW/build3ds/lane-OPENW build3ds/wt/OPENW/build3ds/out/hk_old build3ds/azt/shots/oldrow; do
        find "$e" -exec touch -d "3 days ago" {} +
    done
    find build3ds/wt/MERGEDW/build3ds/out/hk_old build3ds/wt/OPENW/build3ds/out/hk_old -exec touch -d "3 days ago" {} + 2>/dev/null || true
    cd "$ROOT"
}

exists() { [ -e "$M/$1" ] && echo yes || echo no; }
expect() { [ "$(exists "$1")" = "$2" ] || fail "$1 exists=$(exists "$1"), want $2 ($3)"; }

# Case 1: 50 GB free: nothing removed, exit 0.
make_tree; M="$T/main"
sh "$G" --root "$M" --free-gb 50 > "$T/c1.txt" || fail "case 1 rc $?"
expect build3ds/lane-OLD yes "50 GB: no cleanup"; expect build3ds/basebin/b8 yes "50 GB: no cleanup"

# Case 2: 30 GB free: cleanup runs, exit 0.
make_tree; M="$T/main"
sh "$G" --root "$M" --free-gb 30 > "$T/c2.txt" || fail "case 2 rc $? (want 0)"
expect build3ds/lane-main yes "lane-main is never removed"
expect build3ds/lane-OLD no "old main-folder lane removed"
expect build3ds/lane-NEW yes "fresh lane kept"
expect build3ds/wt/MERGEDW/build3ds/lane-MERGEDW no "merged worktree lane removed"
expect build3ds/wt/MERGEDW/build3ds/out/hk_old no "merged worktree old out entry removed"
expect build3ds/wt/OPENW/build3ds/lane-OPENW no "old lane of the unmerged worktree removed (lane rule)"
expect build3ds/wt/OPENW/build3ds/out/hk_old yes "unmerged worktree out entry kept (merged rule only)"
expect build3ds/wt/OPENW/build3ds/out/hk_new yes "fresh out entry kept"
expect build3ds/azt/shots/oldrow no "old azt shot folder removed"
expect build3ds/azt/shots/newrow yes "fresh azt shot folder kept"
expect 3ds/logs/builds/pm_3ds_1.3dsx yes "newest build kept"
expect 3ds/logs/builds/pm_3ds_5.elf yes "5th build kept"
expect 3ds/logs/builds/pm_3ds_6.3dsx no "6th build removed"
expect 3ds/logs/builds/pm_3ds_7.elf no "7th build removed"
expect build3ds/basebin/b6 yes "6th base (newest 6) kept"
expect build3ds/basebin/b7 yes "base named in runs.jsonl kept"
expect build3ds/basebin/b8 no "oldest unnamed base removed"
expect f.txt yes "tracked source kept"
expect build3ds/wt/OPENW/g.txt yes "unmerged worktree source kept"

# Case 3: 10 GB free: cleanup, still below 15: DISK LOW line and exit 3.
make_tree; M="$T/main"
rc=0; sh "$G" --root "$M" --free-gb 10 > "$T/c3.txt" || rc=$?
[ "$rc" = 3 ] || fail "case 3 rc $rc (want 3)"
grep -q "^DISK LOW: 10 GB free$" "$T/c3.txt" || fail "case 3 no DISK LOW line"
expect build3ds/lane-OLD no "case 3 cleanup ran"
echo "diskguard test: ok"
