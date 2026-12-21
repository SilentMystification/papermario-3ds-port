#!/bin/sh
# disk_guard.sh: free-space guard for the build tree (DISKGC). Called at the start of 3ds/build.sh and 3ds/run_azahar.sh and
# after a merge in 3ds/tools/merge_row.sh. Prints "disk: <n> GB free" for the filesystem of the main folder.
# Below 40 GB free it runs the safe cleanup. Each class removes only regenerable files:
#   merged: build3ds/wt/<n>/build3ds/lane-* and build3ds/wt/<n>/build3ds/out/* of a worktree whose branch is merged into main.
#   lane:   build3ds/lane-* of the main folder (not lane-main) and build3ds/wt/<n>/build3ds/lane-* of the other worktrees.
#   azt:    build3ds/azt/shots/* and build3ds/azt/logs/* entries.
#   builds: 3ds/logs/builds: all files of a build (stem pm_3ds_<pid>) except the newest 5 builds.
#   bases:  build3ds/basebin/* and build3ds/basecache/* except the newest 6 per store and any name that runs.jsonl names.
# A lane, out or azt entry is removed only when no file in it changed for 1 day (merged, lane and azt rules). A build, base
# or lane is never removed by the merged rule before its own age test.
# Still below 15 GB free after the cleanup: prints "DISK LOW: <n> GB free", the 5 biggest paths, and exits 3.
# Usage: sh 3ds/tools/disk_guard.sh [--root DIR] [--free-gb N]
#   --root DIR: the main folder to act on (default: the main worktree of this checkout).
#   --free-gb N: a fixed free reading used for both checks (for the host test 3ds/tests/diskguard/run.sh).
set -u
ROOT=""; FIXED=""
while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT=$2; shift 2 ;;
        --free-gb) FIXED=$2; shift 2 ;;
        *) echo "disk_guard: unknown option $1" >&2; exit 2 ;;
    esac
done
if [ -z "$ROOT" ]; then ROOT=$(cd "$(git rev-parse --git-common-dir)/.." && pwd); fi
TOOLS=$(cd "$(dirname "$0")" && pwd)
cd "$ROOT" || exit 2
RUNS=$(sh "$TOOLS/store_path.sh" runs.jsonl) # PIPE4 B: the central store of this main folder
freed=0

free_gb() {
    if [ -n "$FIXED" ]; then echo "$FIXED"; return; fi
    df -Pk "$ROOT" | awk 'NR==2 {print int($4 / 1048576)}'
}

# old ENTRY: nothing in it (or it) changed for 1 day.
old() { [ -z "$(find "$1" -mmin -1440 -print -quit 2>/dev/null)" ]; }

# rm_entry PATH: removes an old entry and counts its KB.
rm_entry() {
    kb=$(du -sk "$1" 2>/dev/null | cut -f1); kb=${kb:-0}
    echo "disk_guard: remove $1 ($kb KB)"
    rm -rf -- "$1"
    freed=$((freed + kb))
}

clean_merged() {
    merged=$(git branch --merged main --format='%(refname:short)' 2>/dev/null) || return 0
    [ -n "$merged" ] || return 0
    for w in build3ds/wt/*/; do
        [ -d "$w" ] || continue
        b=$(git -C "$w" symbolic-ref --short -q HEAD 2>/dev/null) || continue
        printf '%s\n' "$merged" | grep -qx "$b" || continue
        for e in "$w"build3ds/lane-* "$w"build3ds/out/*; do
            [ -e "$e" ] || continue
            old "$e" && rm_entry "$e"
        done
    done
}

clean_lanes() {
    for e in build3ds/lane-* build3ds/wt/*/build3ds/lane-*; do
        [ -d "$e" ] || continue
        case "$e" in build3ds/lane-main) continue ;; esac
        old "$e" && rm_entry "$e"
    done
}

clean_azt() {
    for e in build3ds/azt/shots/* build3ds/azt/logs/*; do
        [ -e "$e" ] || continue
        old "$e" && rm_entry "$e"
    done
}

clean_builds() {
    d=3ds/logs/builds
    [ -d "$d" ] || return 0
    # stems newest first; every stem after the first 5 goes
    ls -t "$d" | sed 's/\.[^.]*$//' | awk '!s[$0]++' | tail -n +6 | while IFS= read -r stem; do
        for f in "$d/$stem".*; do
            [ -f "$f" ] || continue
            kb=$(du -sk "$f" | cut -f1)
            echo "disk_guard: remove $f ($kb KB)"
            rm -f -- "$f"
        done
    done
}

# keep_store DIR N: the newest N entries of DIR and the entries that runs.jsonl names are kept, the rest go.
keep_store() {
    s=$1; n=$2
    [ -d "$s" ] || return 0
    ls -td "$s"/*/ 2>/dev/null | tail -n +$((n + 1)) | while IFS= read -r e; do
        name=$(basename "$e")
        if [ -f "$RUNS" ] && grep -qF "$name" "$RUNS"; then continue; fi
        kb=$(du -sk "$e" | cut -f1)
        echo "disk_guard: remove $e ($kb KB)"
        rm -rf -- "$e"
    done
}

clean_bases() {
    keep_store build3ds/basebin 6
    keep_store build3ds/basecache 6
}

biggest() {
    for p in build3ds/* build3ds/wt/*/build3ds/out build3ds/wt/*/build3ds/lane-* 3ds/logs/builds; do
        [ -e "$p" ] && du -sk "$p" 2>/dev/null
    done | sort -rn | head -5 | awk '{printf "%10d KB  %s\n", $1, $2}'
}

free=$(free_gb)
echo "disk: $free GB free"
if [ "$free" -lt 40 ]; then
    clean_merged
    clean_lanes
    clean_azt
    clean_builds
    clean_bases
    echo "disk_guard: cleanup freed $freed KB"
    free=$(free_gb)
    echo "disk: $free GB free after cleanup"
fi
if [ "$free" -lt 15 ]; then
    echo "DISK LOW: $free GB free"
    echo "5 biggest paths:"
    biggest
    exit 3
fi
exit 0
