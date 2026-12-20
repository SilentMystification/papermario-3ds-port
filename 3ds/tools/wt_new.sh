#!/bin/sh
# wt_new.sh <row> [<from>]: a new worktree build3ds/wt/<row> on branch <row> from <from> (default main), with the .wt_keep file wt_gc.sh reads.
# Also: the libs/ctr-devkit submodule, and the git-ignored generated files that build.sh writes (copied from the main worktree when present).
# No asset copy: build.sh and nd_host_test.sh read assets/us and ver/us/build from the main worktree.
# Usage (any worktree or the main one): sh 3ds/tools/wt_new.sh <row> [<from>]
set -e
row=$1
from=${2:-main}
[ -n "$row" ] || { echo "usage: sh 3ds/tools/wt_new.sh <row> [<from>]" >&2; exit 2; }
MAIN=$(cd "$(git rev-parse --git-common-dir)/.." && pwd)
cd "$MAIN"
mkdir -p build3ds/wt
git worktree add "build3ds/wt/$row" -b "$row" "$from"
W="$MAIN/build3ds/wt/$row"
touch "$W/.wt_keep"
# KITGUARD: when the gitlink of <from> is not a commit of main's submodule store, the update fails. Fall back to the
# commit main has checked out (the base gitlink of main); the worktree submodule gets it and the fallback is printed.
sub=libs/ctr-devkit
if ! git -C "$W" -c protocol.file.allow=always submodule update --init "$sub"; then
    fb=$(git -C "$MAIN/$sub" rev-parse HEAD 2>/dev/null) || { echo "wt_new: refused: main has no checked-out commit for $sub" >&2; exit 2; }
    if [ ! -e "$W/$sub/.git" ]; then echo "wt_new: refused: submodule $sub is not cloned in $W" >&2; exit 2; fi
    echo "wt_new: WARN submodule $sub gitlink of $from is not in main's store; using base commit $fb"
    git -C "$W/$sub" -c advice.detachedHead=false checkout -q "$fb" || { echo "wt_new: refused: base commit $fb not in $W/$sub" >&2; exit 2; }
fi
# Agents write their tool output here (build3ds/out): it goes away with the worktree.
mkdir -p "$W/build3ds/out"
# GENFILES: git-ignored outputs of build.sh (GEN_FILES and the map_restore files). Copy each one the main worktree has.
for f in 3ds/src/nd_gfx_tab.c 3ds/src/nd_ntab_descs.c 3ds/src/nd_pso_tab.c 3ds/src/nd_imgfx_tab.c 3ds/include/texkey_patch.h \
         3ds/src/map_restore_table.c 3ds/ld/map_restore.ld 3ds/ld/map_restore_bss.ld; do
    if [ -f "$MAIN/$f" ] && [ ! -f "$W/$f" ]; then
        cp "$MAIN/$f" "$W/$f"
        echo "copied $f"
    elif [ ! -f "$MAIN/$f" ]; then
        echo "not in main, build.sh writes it: $f"
    fi
done
echo "worktree build3ds/wt/$row on branch $row (from $from)"
echo "build: PM_ROW=$row PM_LANE=$row sh 3ds/build.sh"
