#!/bin/sh
# game_local.sh: game-derived files stay out of git (ws_ASSETGIT). They are local copies in each worktree.
# GAME_LOCAL_LIST is the one list of those paths (globs). The guard (nd_host_test.sh) fails when git tracks one.
# Usage: sh 3ds/tools/game_local.sh fill <main> [<dst>]  copy each listed file that <main> has and <dst> (default .) lacks
#                                                       (wt_new.sh, nd_host_test.sh). Same folder: nothing.
#        sh 3ds/tools/game_local.sh drop <main> <wt>    remove the copies in <wt> that <main> also has (wt_gc.sh, kept worktrees)
#        sh 3ds/tools/game_local.sh need <path>...      exit 0 when every path exists; else print
#                                                       `skipped: no local golden <path>` for each missing path, exit 1
#        sh 3ds/tools/game_local.sh guard [--seed]      exit 1 when git tracks a listed path. --seed adds a fake tracked path
#                                                       first, so the guard must fail (nd_host_test.sh checks that).
GAME_LOCAL_LIST="3ds/golden/*.png 3ds/tests/ndref/ndref_*.bin 3ds/tests/ndref/picbase_census_toad_*.ppm 3ds/tests/ndwalk/*.bin 3ds/tests/flame/n64_isk03.bin 3ds/tests/corpus/order1_sample.gvin"
cmd=$1; shift
case "$cmd" in
fill)
    m=$1; d=${2:-.}
    [ -n "$m" ] || { echo "usage: game_local.sh fill <main> [<dst>]" >&2; exit 2; }
    [ "$(cd "$m" && pwd)" = "$(cd "$d" && pwd)" ] && exit 0
    for p in $GAME_LOCAL_LIST; do
        for f in "$m"/$p; do
            [ -f "$f" ] || continue
            r=${f#"$m"/}
            [ -f "$d/$r" ] && continue
            mkdir -p "$d/$(dirname "$r")"
            cp "$f" "$d/$r" && echo "local copy $r"
        done
    done
    ;;
drop)
    m=$1; w=$2
    [ -n "$m" ] && [ -n "$w" ] || { echo "usage: game_local.sh drop <main> <wt>" >&2; exit 2; }
    for p in $GAME_LOCAL_LIST; do
        for f in "$w"/$p; do
            [ -f "$f" ] || continue
            r=${f#"$w"/}
            [ -f "$m/$r" ] || continue
            rm -f "$f" && echo "drop local copy $r"
        done
    done
    ;;
need)
    miss=0
    for f in "$@"; do
        [ -f "$f" ] || { echo "skipped: no local golden $f"; miss=1; }
    done
    exit $miss
    ;;
guard)
    bad=0; extra=""
    [ "$1" = --seed ] && extra="3ds/golden/seed_fault.png"
    set -f   # the patterns stay patterns: no pathname expansion against the files on disk
    for f in $(git ls-files) $extra; do
        for p in $GAME_LOCAL_LIST; do
            case "$f" in $p) echo "FAIL game-derived file tracked (ws_ASSETGIT): $f"; bad=1 ;; esac
        done
    done
    set +f
    [ "$bad" = 0 ] && echo "game_local guard ok (no tracked game-derived file)"
    exit $bad
    ;;
*)
    echo "usage: game_local.sh fill|drop|need|guard ..." >&2; exit 2
    ;;
esac
