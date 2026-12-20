#!/bin/sh
# PIPETEST pipe_doctor: the pipeline invariants of the main folder (any folder of the repo). Prints one line per violation,
#   DOCTOR FAIL <what>; fix: <fix command>
# and exits 1; prints "DOCTOR OK" and exits 0 when none is violated. post_merge.sh runs it first and stops at once (rc 6).
# Checks:
#   kit      the kit checkout of the main folder is the gitlink of its HEAD (and of build3ds/wt/postmerge, when it exists)
#   store    the kit module store of the main folder has the gitlink commit of its HEAD
#   hostkey  no build3ds/out/hostkey_* folder is older than 30 min without a busy marker younger than 30 min
#   disk     free disk of the main folder is over 20 GB (PIPE_DOCTOR_FREE_KB: a seam for the host test)
#   fail     no build3ds/out/postmerge_FAIL.txt whose commit is an ancestor of HEAD while the post-merge check of HEAD passed
set -u
MAIN=$(cd "$(git rev-parse --git-common-dir)/.." && pwd) || exit 2
cd "$MAIN" || exit 2
nbad=0
bad() { echo "DOCTOR FAIL $1; fix: $2"; nbad=1; }

# kit (the main folder and the postmerge worktree): the checkout HEAD equals the gitlink of the tree's HEAD
kitchk() { # <tree>
    g=$(git -C "$1" ls-tree HEAD libs/ctr-devkit 2>/dev/null | awk '{print $3}')
    [ -n "$g" ] || return 0
    h=$(git -C "$1/libs/ctr-devkit" rev-parse HEAD 2>/dev/null)
    [ "$h" = "$g" ] || bad "kit of $1 is ${h:-not checked out} but its gitlink is $g" "git -C $1 submodule update --init libs/ctr-devkit"
}
kitchk "$MAIN"
[ -e "$MAIN/build3ds/wt/postmerge/.git" ] && kitchk "$MAIN/build3ds/wt/postmerge"

# store: the gitlink commit of HEAD is in the kit module store of the main folder
g=$(git ls-tree HEAD libs/ctr-devkit 2>/dev/null | awk '{print $3}')
if [ -n "$g" ] && ! git -C "$MAIN/libs/ctr-devkit" cat-file -e "$g^{commit}" 2>/dev/null; then
    bad "kit commit $g of HEAD is not in the kit module store of $MAIN" "sh 3ds/tools/merge_row.sh <row> (KITGUARD fetches it from the row worktree)"
fi

# hostkey: a stale folder (no change for 30 min) with no busy marker younger than 30 min
for d in $(ls -d build3ds/out/hostkey_*/ 2>/dev/null); do
    [ -n "$(find "$d" -maxdepth 0 -mmin +30 2>/dev/null)" ] || continue
    [ -n "$(find "$d/busy" -mmin -30 2>/dev/null)" ] || bad "stale hostkey folder $d (over 30 min, no busy marker)" "rm -rf $d"
done

# disk: free space of the main folder, in KB, over 20 GB
free=${PIPE_DOCTOR_FREE_KB:-$(df -Pk "$MAIN" 2>/dev/null | awk 'NR == 2 {print $4}')}
[ -n "$free" ] && [ "$free" -gt 20971520 ] 2>/dev/null || bad "free disk ${free:-unknown} KB is at most 20 GB" "sh 3ds/tools/disk_guard.sh"

# fail: a FAIL file whose fix is in HEAD (its commit is an ancestor of HEAD, and the check of HEAD passed) is a leftover
F=build3ds/out/postmerge_FAIL.txt
if [ -f "$F" ]; then
    fc=$(sed -n 's/^commit //p' "$F" | head -n 1)
    s=$(git rev-parse --short HEAD)
    if [ -n "$fc" ] && [ "$fc" != "$(git rev-parse HEAD)" ] && git merge-base --is-ancestor "$fc" HEAD 2>/dev/null && grep -q "rc 0 " "build3ds/out/post_merge_$s.done" 2>/dev/null; then
        bad "leftover $F: its commit $fc is fixed by HEAD $s" "rm -f $F"
    fi
fi

if [ "$nbad" = 0 ]; then echo "DOCTOR OK"; exit 0; fi
exit 1
