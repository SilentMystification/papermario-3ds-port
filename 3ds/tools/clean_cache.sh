#!/bin/sh
# CLEANCACHE: lists (default) or removes (--apply) the reclaimable disk use of the project. Three classes, nothing else:
#   docker   dangling volumes named pm3ds-* (not pm3ds-ccache*, pm3ds-gconvobj*: rebuild cost), and the stopped containers of pm3ds-host:1.
#   hostcache  build3ds/out/hostcache entries of the main folder not changed for 3 days (whole-run replay entries).
#   worktree a worktree build3ds/wt/<n> whose branch is merged into main, with no uncommitted file (.wt_keep is not one),
#            not detached, and no docs/handoff/row_<n>.md on main. Removed with git worktree remove (no --force), then git branch -d.
# Not listed, not touched: volumes of other projects, the caches of the main folder (hostgfx, hostsel, gfxcache), the ccache and
# gconvobj volumes, and any dirty or unmerged worktree.
# Usage: sh 3ds/tools/clean_cache.sh            (list)
#        sh 3ds/tools/clean_cache.sh --apply    (remove the listed entries)
set -u
APPLY=0; [ "${1:-}" = --apply ] && APPLY=1
MAIN=$(cd "$(git rev-parse --git-common-dir)/.." && pwd) || exit 2
cd "$MAIN" || exit 2
run() { if [ "$APPLY" = 1 ]; then "$@"; else echo "would: $*"; fi; }

echo "== docker"
for v in $(docker volume ls -q -f dangling=true 2>/dev/null | grep '^pm3ds-' | grep -v -E '^pm3ds-(ccache|gconvobj)'); do
    echo "volume $v"; run docker volume rm "$v" >/dev/null
done
for c in $(docker ps -aq -f status=exited -f ancestor=pm3ds-host:1 2>/dev/null); do
    echo "container $c (exited pm3ds-host:1)"; run docker rm "$c" >/dev/null
done

echo "== hostcache (older than 3 days)"
for e in $(find build3ds/out/hostcache -mindepth 1 -maxdepth 1 -mtime +3 2>/dev/null); do
    echo "entry $e ($(du -sk "$e" | cut -f1) KB)"; run rm -rf -- "$e"
done

echo "== worktrees (merged, clean)"
for w in build3ds/wt/*/; do
    [ -d "$w" ] || continue
    n=$(basename "$w")
    b=$(git -C "$w" symbolic-ref --short -q HEAD 2>/dev/null) || { echo "keep $n: detached"; continue; }
    [ "$b" = main ] && { echo "keep $n: branch main"; continue; }
    git merge-base --is-ancestor "$b" main 2>/dev/null || { echo "keep $n: branch $b not merged"; continue; }
    if git -C "$w" status --porcelain 2>/dev/null | grep -v -x '?? .wt_keep' | grep -q .; then echo "keep $n: uncommitted files"; continue; fi
    if git cat-file -e "main:docs/handoff/row_$n.md" 2>/dev/null; then echo "keep $n: row file on main"; continue; fi
    echo "worktree $n (branch $b, $(du -sm "$w" | cut -f1) MB)"
    if [ "$APPLY" = 1 ]; then
        git worktree remove "$w" || { echo "kept $n: git refused (see above)"; continue; }
        git branch -d "$b" || echo "branch $b kept"
    else
        echo "would: git worktree remove $w; git branch -d $b"
    fi
done
