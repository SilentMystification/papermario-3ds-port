#!/bin/sh
# wt_gc.sh: remove the build3ds disk use of finished work.
# Removes, for every worktree under build3ds/wt whose branch is merged into main (or whose HEAD is detached):
#   the worktree (git worktree remove --force), its lane folder build3ds/lane-<name>, and its docker volumes
#   pm3ds-src-<name> and pm3ds-build-<name> (BUILDO: builds no longer make lane volumes; VOLSWEEP below removes old ones).
#   its pm_3ds_<name>.3dsx copies (the Azahar sdmc folder and build3ds/azslots/slot*/user/sdmc/3ds/PaperMario)
#   and its shot folders build3ds/azt/shots/*/<name>.
# Also removes build-at folders build3ds/at_* and lanes build3ds/lane-* that have no worktree, except a build-at folder
# whose .build_at_in_use marker is under 12 h old (a build-at is running on it).
# In kept worktrees, deletes the git-ignored copies assets/us and ver/us/build when the main worktree has them (MB printed).
# Keeps: worktrees with a .wt_keep file (an agent works there; it deleted core20 mid-row on 2026-11-08) or uncommitted
# tracked changes, worktrees whose branch has commits not in main (unmerged work), worktrees whose branch tip is on the
# first-parent line of main (a fresh branch with no commit of its own yet: an agent may work in it; ls3 was
# deleted that way on 2026-11-07; remove a fast-forwarded one with --only), names given with --keep, the main lane
# (build3ds itself), build3ds/azslots, build3ds/azt, build3ds/archive.
# Before a removal, the uncommitted diff of a dirty worktree is saved to build3ds/archive/wt_<name>_dirty.patch,
# and its untracked *.patch / *.diff files are copied to build3ds/archive/.
# Usage: sh 3ds/tools/wt_gc.sh            (dry run: prints what it would remove)
#        sh 3ds/tools/wt_gc.sh --apply    (removes)
#        sh 3ds/tools/wt_gc.sh --apply --keep fb4,ub1
#        sh 3ds/tools/wt_gc.sh --apply --only tdc   (only these names: other worktrees, stale folders, lanes and
#                                                    build-at folders are not touched; skips the first-parent check)
set -u
APPLY=0; KEEP=","; ONLY=""
while [ $# -gt 0 ]; do
    case "$1" in
        --apply) APPLY=1; shift ;;
        --dry-run) APPLY=0; shift ;;
        --keep) KEEP=",$2,"; shift 2 ;;
        --only) ONLY=",$2,"; shift 2 ;;
        *) echo "unknown option $1"; exit 2 ;;
    esac
done
cd "$(git rev-parse --show-toplevel)" || exit 1
mkdir -p build3ds/archive
run() { if [ $APPLY = 1 ]; then "$@"; else echo "would: $*"; fi; }
# CLEANB: a removed worktree or lane takes its Azahar copies and shot folders with it (one place for this).
drop_lane_volumes() {
    for v in "pm3ds-src-$1" "pm3ds-build-$1"; do
        if docker volume inspect "$v" >/dev/null 2>&1; then echo "remove volume $v"; run docker volume rm "$v"; fi
    done
}
drop_lane_copies() {
    n=$1
    az=""
    [ -n "${APPDATA:-}" ] && az="$(cygpath -u "$APPDATA" 2>/dev/null)/Azahar/sdmc/3ds/PaperMario"
    for d in "$az" build3ds/azslots/slot*/user/sdmc/3ds/PaperMario; do
        f="$d/pm_3ds_$n.3dsx"
        if [ -n "$d" ] && [ -f "$f" ]; then echo "remove copy $f"; run rm -f -- "$f"; fi
    done
    for s in build3ds/azt/shots/*/"$n"; do
        if [ -d "$s" ]; then echo "remove shots $s"; run rm -rf -- "$s"; fi
    done
}
# A row is done when its branch is merged into main and docs/handoff/row_<name>.md is not on main (the row file is deleted by the completing commit).
row_done() {
    b=$(git -C "$2" symbolic-ref --short -q HEAD || echo DETACHED)
    [ "$b" != DETACHED ] || return 1
    git merge-base --is-ancestor "$b" main 2>/dev/null || return 1
    ! git cat-file -e "main:docs/handoff/row_$1.md" 2>/dev/null
}
keep_wt=","
for w in build3ds/wt/*/; do
    [ -d "$w" ] || continue
    n=$(basename "$w")
    # --only: every other folder is out of scope (stale folders too), not kept.
    if [ -n "$ONLY" ]; then case "$ONLY" in *",$n,"*) ;; *) continue ;; esac; fi
    case "$KEEP" in *",$n,"*) keep_wt="$keep_wt$n,"; echo "keep $n (--keep)"; continue ;; esac
    if [ -e "$w.wt_keep" ] && ! row_done "$n" "$w"; then keep_wt="$keep_wt$n,"; echo "keep $n (.wt_keep: an agent works here, $(du -sm "$w" 2>/dev/null | cut -f1) MB)"; continue; fi
    case "$(git -C "$w" rev-parse --absolute-git-dir 2>/dev/null)" in
        */worktrees/*) ;;
        *) echo "remove stale folder $n (not a registered worktree)"; run rm -rf -- "build3ds/wt/$n"; continue ;;
    esac
    if [ -n "$(git -C "$w" status --porcelain -uno -- . ':!3ds/logs/perf/runs.jsonl' 2>/dev/null)" ]; then
        keep_wt="$keep_wt$n,"; echo "keep $n (uncommitted tracked changes)"; continue
    fi
    if [ -n "$ONLY" ]; then case "$ONLY" in *",$n,"*) ;; *) keep_wt="$keep_wt$n,"; continue ;; esac; fi
    b=$(git -C "$w" symbolic-ref --short -q HEAD || echo DETACHED)
    if [ -z "$ONLY" ] && [ "$b" != DETACHED ] && git rev-list --first-parent main | grep -qx "$(git rev-parse "$b")"; then
        keep_wt="$keep_wt$n,"; echo "keep $n (branch $b has no commit of its own: fresh worktree, use --only to remove)"; continue
    fi
    if [ "$b" != DETACHED ] && ! git merge-base --is-ancestor "$b" main 2>/dev/null; then
        keep_wt="$keep_wt$n,"; echo "keep $n (branch $b has $(git rev-list --count main.."$b") commits not in main, $(du -sm "$w" 2>/dev/null | cut -f1) MB)"; continue
    fi
    if [ -n "$(git -C "$w" status --porcelain -- . ':!3ds/logs/perf/runs.jsonl' 2>/dev/null | grep -v '^??')" ]; then
        run sh -c "git -C '$w' diff -- . ':!3ds/logs/perf/runs.jsonl' > build3ds/archive/wt_${n}_dirty.patch"
    fi
    (cd "$w" && git ls-files --others --exclude-standard | grep -E '\.(patch|diff)$') | while read -r f; do run cp "$w$f" build3ds/archive/; done
    echo "remove worktree $n ($b)"
    run git worktree remove --force --force "build3ds/wt/$n"
    drop_lane_copies "$n"
    drop_lane_volumes "$n"
done
# WTASSETS: a kept worktree may still hold copies of the git-ignored inputs (assets/us, ver/us/build, made before wt_new.sh).
# build.sh reads them from the main worktree, so a copy goes when the main worktree has it. Only kept worktrees; tracked files untouched.
MAINW=$(cd "$(git rev-parse --git-common-dir)/.." && pwd)
asset_mb=0
for w in build3ds/wt/*/; do
    [ -d "$w" ] || continue
    n=$(basename "$w")
    case "$keep_wt" in *",$n,"*) ;; *) continue ;; esac
    for d in assets/us ver/us/build; do
        [ -d "$w$d" ] && [ -d "$MAINW/$d" ] || continue
        mb=$(du -sm "$w$d" 2>/dev/null | cut -f1); mb=${mb:-0}
        echo "asset copy $w$d ($mb MB)"
        run rm -rf -- "$w$d"
        asset_mb=$((asset_mb + mb))
    done
done
for w in build3ds/wt/*/; do
    [ -d "$w" ] || continue
    n=$(basename "$w")
    case "$keep_wt" in *",$n,"*) ;; *) continue ;; esac
    if [ $APPLY = 1 ]; then sh "$MAINW/3ds/tools/game_local.sh" drop "$MAINW" "$w"; else echo "would: game_local drop $w"; fi
done
if [ $APPLY = 1 ]; then echo "asset copies removed from kept worktrees: $asset_mb MB"; else echo "asset copies in kept worktrees: $asset_mb MB would be freed"; fi
run git worktree prune
# MERGELANE (DISKGC): --only <row> (merge_row.sh, after a merge) always removes the row's lane folder build3ds/lane-<row>, its Azahar
# copies and its shot folders, and the asset copies in its worktree, also when the worktree itself is kept (dirty).
if [ -n "$ONLY" ]; then
    mrow=$(printf '%s' "$ONLY" | tr -d ,)
    if [ -d "build3ds/lane-$mrow" ]; then echo "remove lane build3ds/lane-$mrow"; run rm -rf -- "build3ds/lane-$mrow"; fi
    drop_lane_copies "$mrow"
    for d in assets/us ver/us/build; do
        if [ -d "build3ds/wt/$mrow/$d" ]; then echo "asset copy build3ds/wt/$mrow/$d"; run rm -rf -- "build3ds/wt/$mrow/$d"; fi
    done
fi
# Lane loop: skipped with --only (it names worktrees only). A build-at folder (bench.py scratch_build writes
# .build_at_in_use at its start, and removes the folder at its end) is kept while the marker is under 12 h old:
# a build-at running now uses its folder and its volumes (wt_gc --apply removed one mid-run on 2026-11-08).
for l in build3ds/lane-* build3ds/at_*; do
    [ -n "$ONLY" ] && break
    [ -d "$l" ] || continue
    case "$l" in build3ds/lane-main) continue ;; esac  # main's push-ready build: never removed
    n=$(basename "$l"); n=${n#lane-}
    case "$keep_wt" in *",$n,"*) continue ;; esac
    [ -d "build3ds/wt/$n" ] && continue
    # In use: the marker (new build-at runs) or a file written in the last 30 min (any build-at run, marker or not).
    if [ -n "$(find "$l" -maxdepth 1 -name .build_at_in_use -mmin -720 -print -quit 2>/dev/null)" ] || [ -n "$(find "$l" -maxdepth 3 -type f -mmin -30 -print -quit 2>/dev/null)" ]; then echo "keep $l (build-at in use)"; continue; fi
    echo "remove lane $l"
    run rm -rf -- "$l"
    drop_lane_copies "$n"
    drop_lane_volumes "$n"
done
# SWEEP: leftovers of finished scratch work in build3ds (skipped with --only). A folder goes when no file in it is newer than 12 h.
# A loose *.txt *.log *.py *.png goes when its name starts with <NAME>_ (the part before the first _) and no worktree folder NAME exists.
# Never removed (sweep and lane loop): build3ds/hw_* (console logs and dumps), build3ds/lane-main, build3ds/azslots,
# build3ds/basecache, build3ds/main_build.log, build_key.txt, hw_live_log_*.txt, crash_stack_addrs.txt, pm_3ds.*.
if [ -z "$ONLY" ]; then
    sweep_before=$(du -sm build3ds 2>/dev/null | cut -f1)
    for d in build3ds/clean* build3ds/wt_commit* build3ds/wt_base* build3ds/cen_src* build3ds/wt_ui* build3ds/ftp_* build3ds/rvtmp build3ds/final*_png build3ds/jfix build3ds/review build3ds/nat; do
        [ -d "$d" ] || continue
        case "$d" in build3ds/hw_*|build3ds/lane-main|build3ds/azslots|build3ds/basecache) continue ;; esac
        if [ -n "$(find "$d" -mmin -720 -print -quit 2>/dev/null)" ]; then echo "keep $d (a file newer than 12 h)"; continue; fi
        echo "remove stale folder $d"
        run rm -rf -- "$d"
    done
    for dir in build3ds build3ds/wt; do
        find "$dir" -maxdepth 1 -type f \( -name '*.txt' -o -name '*.log' -o -name '*.py' -o -name '*.png' \) -mmin +720 2>/dev/null | while IFS= read -r f; do
            base=$(basename "$f")
            case "$base" in build_key.txt|hw_*|main_build.log|crash_stack_addrs.txt|pm_3ds.*) continue ;; esac
            case "$base" in *_*) ;; *) continue ;; esac
            name=${base%%_*}
            [ -n "$name" ] || continue
            [ -d "build3ds/wt/$name" ] && continue
            echo "remove loose file $f (no worktree $name)"
            run rm -f -- "$f"
        done
    done
    sweep_after=$(du -sm build3ds 2>/dev/null | cut -f1)
    if [ $APPLY = 1 ]; then echo "sweep freed $((sweep_before - sweep_after)) MB (build3ds $sweep_before -> $sweep_after MB)"; else echo "sweep: build3ds $sweep_before MB; dry run frees nothing"; fi
fi
# VOLSWEEP (BUILDO): the build workspaces belong to the build slots (pm3ds-wssrc-ws<k>, pm3ds-wsbuild-ws<k>, 3ds/build.sh). Lane
# volumes of older builds (pm3ds-src-<lane>, pm3ds-build-<lane>, pm3ds-work-<lane>) and cold volumes over 2 h old (a cold build
# removes its own at the end) go; asset volumes other than the newest 2 go. docker volume rm refuses a volume that a container
# uses. The old shape store build3ds/gencache/shape (the shapes now live in the volume pm3ds-shape) goes. Skipped with --only.
if [ -z "$ONLY" ] && command -v docker >/dev/null 2>&1; then
    now=$(date +%s)
    docker volume ls -q 2>/dev/null | grep -E '^pm3ds-(src|build|work|assets|shape|wssrc|wsbuild)-' | while read -r v; do
        case "$v" in pm3ds-wssrc-ws[0-9]*|pm3ds-wsbuild-ws[0-9]*|pm3ds-shape) continue ;; esac
        case "$v" in
            *-cold[0-9]*)
                c=$(docker volume inspect -f '{{.CreatedAt}}' "$v" 2>/dev/null | cut -c1-19 | sed 's/T/ /')
                ct=$(date -d "$c" +%s 2>/dev/null || echo "$now")
                [ $((now - ct)) -gt 7200 ] || continue ;;
            pm3ds-assets-*)
                docker volume ls -q | grep -E '^pm3ds-assets-[0-9a-f]{16}$' | xargs -r docker volume inspect -f '{{.CreatedAt}} {{.Name}}' | sort -r | sed -n '1,2s/.* //p' | grep -qx "$v" && continue ;;
        esac
        echo "remove volume $v"; run docker volume rm "$v" >/dev/null 2>&1 || echo "volume $v in use, kept"
    done
    MAINW=$(cd "$(git rev-parse --git-common-dir)/.." && pwd)
    if [ -d "$MAINW/build3ds/gencache/shape" ]; then echo "remove old shape store $MAINW/build3ds/gencache/shape"; run rm -rf -- "$MAINW/build3ds/gencache/shape"; fi
fi
[ $APPLY = 1 ] || echo "dry run: add --apply to remove"
