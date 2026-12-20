#!/bin/sh
# ROOTOWN: one-time repair of root-owned paths in the project folder (left by root docker runs before the --user / chown fixes).
#   sh 3ds/tools/fix_owner.sh                 lists the root-owned top paths of the folder (no change)
#   sh 3ds/tools/fix_owner.sh --apply         chown -R <you> of the listed paths in the allow list only (one docker run each)
#   sh 3ds/tools/fix_owner.sh --apply <path>  the same for one listed path (it must match the allow list)
# Allow list: build3ds/wt/postmerge/..., build3ds/base_..., 3ds/src/nd_*.c (generated). Other paths are printed with the command
# for the orchestrator; this script never chowns them. Never "/" or a path outside the folder.
set -u
ROOT=$(pwd -W 2>/dev/null || pwd)
MODE=list
[ "${1:-}" = --apply ] && MODE=apply && shift
UID_=$(id -u); GID_=$(id -g)
mkdir -p build3ds/out

# top-most root-owned paths (a root-owned directory is listed once, with its contents)
list_root() {
    find . -path ./.git -prune -o -user root -print 2>/dev/null | sed 's#^\./##' | LC_ALL=C sort | awk '
        { if (prev != "" && index($0, prev "/") == 1) next; print; prev = $0 }'
}

allowed() {
    case "$1" in
        build3ds/wt/postmerge/*|build3ds/wt/postmerge|build3ds/base_*) return 0 ;;
        3ds/src/nd_*.c) return 0 ;;
    esac
    return 1
}

if [ "$MODE" = list ]; then
    list_root > build3ds/out/fix_owner_list.txt
    n=$(wc -l < build3ds/out/fix_owner_list.txt)
    echo "root-owned top paths: $n (list: build3ds/out/fix_owner_list.txt)"
    while read -r p; do
        if allowed "$p"; then echo "ALLOW $p"; else echo "OTHER $p"; fi
    done < build3ds/out/fix_owner_list.txt
    echo "orchestrator command for OTHER paths: MSYS_NO_PATHCONV=1 docker run --rm -v \"$ROOT:/w\" alpine chown -R $UID_:$GID_ /w/<path>"
    exit 0
fi

list_root > build3ds/out/fix_owner_list.txt
if [ $# -gt 0 ]; then printf '%s\n' "$@" > build3ds/out/fix_owner_sel.txt; else cp build3ds/out/fix_owner_list.txt build3ds/out/fix_owner_sel.txt; fi
rc=0
while read -r p; do
    case "$p" in ""|.|/*|..|*..*) echo "SKIP bad path: $p"; rc=1; continue ;; esac
    if ! allowed "$p"; then echo "LEFT $p (not in the allow list: orchestrator)"; continue; fi
    MSYS_NO_PATHCONV=1 docker run --rm -v "$ROOT:/w" alpine:3.20 chown -R "$UID_:$GID_" "/w/$p" || { echo "FAIL chown $p"; rc=1; continue; }
    echo "OK chown $p"
done < build3ds/out/fix_owner_sel.txt
exit $rc
