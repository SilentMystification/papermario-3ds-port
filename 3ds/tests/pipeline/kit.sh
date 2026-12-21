#!/bin/sh
# PIPETEST kit routes (ws_PIPETEST item 2; host shell: the host image has no git, see nd_host_test.sh pipeline-host): the kit checkout equals the gitlink after each route that puts a kit into a
# folder: wt_new.sh (new row worktree), postmerge_bg.sh (fresh worktree and reused worktree), bench.py kit_checkout (scratch
# build input) and merge_row.sh (main's kit folder after the merge). Each route runs twice: with the real tools (must pass)
# and with a seeded fault in the tool copy (the kit step skipped; must fail). Fixture: 3ds/tests/pipetest/fixture.sh.
# Prints "pipetest kit: N PASS, M FAIL" lines. Exit 1 on any FAIL.
. 3ds/tests/pipetest/fixture.sh
export PM_SMOKE_E2E=0 # the smoke step runs the e2e in a real tree (the fixture has no run.sh)
export PIPE_DOCTOR_FREE_KB=99999999 # the disk rule is tested in doctor.sh; the fixture folder is small
cat > "$pt_T/wt_gc_stub.sh" <<'STUB'
#!/bin/sh
# stub for wt_gc.sh --apply --only <row>: removes the row worktree only
row=$3
if [ -d "build3ds/wt/$row" ]; then git worktree remove --force "build3ds/wt/$row"; fi
exit 0
STUB
printf '#!/bin/sh\nexit 0\n' > "$pt_T/pm_stub.sh"
# POST_MERGE stub: the kit of the worktree (cwd) is the gitlink of the commit it checks
cat > "$pt_T/post_kit.sh" <<'STUB'
#!/bin/sh
g=$(git ls-tree "$1" libs/ctr-devkit | awk '{print $3}'); h=$(git -C libs/ctr-devkit rev-parse HEAD 2>/dev/null)
if [ -n "$g" ] && [ "$g" = "$h" ]; then echo "kit at gitlink $h"; exit 0; fi
echo "kit stale: gitlink ${g:-none} checkout ${h:-none}"; exit 1
STUB
export WT_GC="$pt_T/wt_gc_stub.sh" POSTMERGE_BG="$pt_T/pm_stub.sh" BASE_ADOPT="true"
export PM_FG_BUILD="true" PM_FG_C0="echo c0gate calls 0 interp 0 state 0" PM_FG_HOST="true" PM_FG_TESTS="true" # merge gate stubs

# route_wt <seed 0|1> <tag>: wt_new.sh of a row from main whose gitlink moved (the kit folder is at the old commit)
route_wt() {
    M="$pt_T/wt$2"; pt_kit_repo "$pt_T/kr_wt$2" v1 >/dev/null && pt_main "$M" "$pt_T/kr_wt$2" >/dev/null || return 1
    pt_kit_commit "$M" v2 >/dev/null || return 1
    [ "$1" = 1 ] && sed -i 's/submodule update --init "\$sub"/submodule status "$sub"/' "$M/3ds/tools/wt_new.sh"
    (cd "$M" && sh 3ds/tools/wt_new.sh rw1 > "$pt_T/o_wt$2" 2>&1) || return 1
    [ "$(pt_kit_head "$M/build3ds/wt/rw1")" = "$(pt_gitlink "$M")" ] && [ -n "$(pt_gitlink "$M")" ]
}

# route_pm <seed 0|1> <tag>: postmerge_bg.sh runner: job 1 fresh worktree at gitlink K1, job 2 reused worktree at gitlink K2
route_pm() {
    M="$pt_T/pm$2"; pt_kit_repo "$pt_T/kr_pm$2" v1 >/dev/null && pt_main "$M" "$pt_T/kr_pm$2" >/dev/null || return 1
    C1=$(pt_git -C "$M" rev-parse HEAD) || return 1
    pt_kit_commit "$M" v2 >/dev/null || return 1
    C2=$(pt_git -C "$M" rev-parse HEAD) || return 1
    [ "$1" = 1 ] && sed -i 's/git -C "\$K" checkout -q -f --detach "\$ksha" || return 20/true/' "$M/3ds/tools/postmerge_bg.sh"
    mkdir -p "$M/build3ds/out/postmerge_q" || return 1
    echo "$C1" > "$M/build3ds/out/postmerge_q/001.job"; echo "$C2" > "$M/build3ds/out/postmerge_q/002.job"
    (cd "$M" && POST_MERGE="$pt_T/post_kit.sh" sh 3ds/tools/postmerge_bg.sh --run > "$pt_T/o_pm$2" 2>&1)
    s1=$(pt_git -C "$M" rev-parse --short "$C1"); s2=$(pt_git -C "$M" rev-parse --short "$C2")
    # QCOLLAPSE: the older queued job 001 is dropped (pm_queue_collapse.sh), so only the newest job 002 runs
    [ ! -e "$M/build3ds/out/postmerge_q/001.job" ] && grep -q "rc 0 " "$M/build3ds/out/post_merge_$s2.done" || return 1
    [ "$(pt_kit_head "$M/build3ds/wt/postmerge")" = "$(pt_gitlink "$M" "$C2")" ]
}

# route_bk <seed 0|1> <tag>: bench.py kit_checkout of a commit whose gitlink is K1 while the kit folder is at K2
route_bk() {
    M="$pt_T/bk$2"; pt_kit_repo "$pt_T/kr_bk$2" v1 >/dev/null && pt_main "$M" "$pt_T/kr_bk$2" >/dev/null || return 1
    C1=$(pt_git -C "$M" rev-parse HEAD) || return 1
    pt_kit_commit "$M" v2 >/dev/null || return 1
    if [ "$1" = 1 ]; then
        # seeded fault: the old copy of the kit folder (the running working files, v2) instead of the gitlink
        rm -rf "$pt_T/bkd$2"; mkdir -p "$pt_T/bkd$2/libs" && cp -r "$M/libs/ctr-devkit" "$pt_T/bkd$2/libs/ctr-devkit" && rm -rf "$pt_T/bkd$2/libs/ctr-devkit/.git"
    else
        python3 -c "
import sys; sys.path.insert(0, '$pt_root/3ds/tools'); import bench
from pathlib import Path; bench.kit_checkout('$C1', Path('$pt_T/bkd$2'), repo=Path('$M'))" > "$pt_T/o_bk$2" 2>&1 || return 1
    fi
    [ "$(cat "$pt_T/bkd$2/libs/ctr-devkit/kit.txt" 2>/dev/null)" = v1 ]
}

# route_mr <seed 0|1> <tag>: the kit commit lands on the kit main first, then a row sets the gitlink to it (PIPE4 C);
# merge_row.sh merges it; main's kit = gitlink
route_mr() {
    M="$pt_T/mr$2"; pt_kit_repo "$pt_T/kr_mr$2" v1 >/dev/null && pt_main "$M" "$pt_T/kr_mr$2" >/dev/null || return 1
    (cd "$M" && sh 3ds/tools/wt_new.sh rowm > "$pt_T/o_wtm$2" 2>&1) || return 1
    KM=$(pt_kit_land "$M" v3) || return 1
    pt_git -C "$M/build3ds/wt/rowm" update-index --cacheinfo "160000,$KM,libs/ctr-devkit" && pt_git -C "$M/build3ds/wt/rowm" commit -q -m "rowm: kit v3" || return 1
    [ "$1" = 1 ] && sed -i 's/submodule update -q -- "\$kpath"/submodule status -- "$kpath"/' "$M/3ds/tools/merge_row.sh"
    (cd "$M" && sh 3ds/tools/merge_row.sh rowm > "$pt_T/o_mr$2" 2>&1) || return 1
    [ "$(pt_kit_head "$M")" = "$(pt_gitlink "$M")" ] && [ -n "$(pt_gitlink "$M")" ] && [ "$(pt_kit_head "$M")" = "$KM" ]
}

# real tools must pass; the seeded copy must fail (seed = 1 is the skipped kit step)
for r in wt pm bk mr; do
    route_$r 0 "${r}r" ; pt_check "kit $r: kit HEAD = gitlink" $?
    route_$r 1 "${r}s" ; rc=$?; [ "$rc" -ne 0 ]; pt_check "kit $r: seeded fault (kit step skipped) fails" $?
done

echo "pipetest kit: $pt_pass PASS, $pt_fail FAIL"
[ "$pt_fail" -eq 0 ] || exit 1
exit 0
