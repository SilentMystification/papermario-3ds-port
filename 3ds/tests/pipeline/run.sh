#!/bin/sh
# PIPETEST pipeline e2e (ws_PIPETEST): the REAL scripts in the real order against a temp fixture repo with a kit submodule
# (3ds/tests/pipetest/fixture.sh). Run from the repo root (git on the host; the host image has no git):
#   sh 3ds/tests/pipeline/run.sh          the real run: stages below, each prints "stage <name>: ok"
#   sh 3ds/tests/pipeline/run.sh seed <name>   the real run with one seeded fault; it must fail at the named stage
#   sh 3ds/tests/pipeline/run.sh all      the real run, then every seed (each must fail at its stage)
# Stages: wt (wt_new.sh row, commit, kit commit in the worktree), dirty (merge_row refuses a dirty main, rc 2), lostkit
# (merge_row refuses a row whose kit gitlink is in no store, rc 9), merge (merge_row merges; main's kit = the row kit),
# failfile (merge_row refuses while postmerge_FAIL.txt exists, rc 8), runner (postmerge_bg.sh --run: a fresh-worktree job,
# then a reused-worktree job after the gitlink moved; post_merge.sh steps 1-4 on the pm_smoke seams).
# Seeds: dirty (stage merge), leftover (merge), nofetch (merge: the kit commit is not fetched into main), kitskip (runner: the
# reused worktree keeps its old kit), smokefail (runner: a smoke step fails).
set -u
ROOT=$(git rev-parse --show-toplevel) || exit 2
cd "$ROOT" || exit 2
self="$ROOT/3ds/tests/pipeline/run.sh"
mode=${1:-real}
if [ "$mode" = all ]; then
    rc=0
    sh "$self" || rc=1
    for s in dirty:merge leftover:merge nofetch:merge kitskip:runner smokefail:runner; do
        n=${s%%:*}; st=${s#*:}
        out=$(sh "$self" seed "$n" 2>&1); r=$?
        if [ "$r" -ne 0 ] && printf '%s\n' "$out" | grep -q "^PIPELINE FAIL stage $st:"; then
            echo "seed $n: caught at stage $st"
        else
            echo "seed $n: NOT caught at stage $st (rc $r)"; printf '%s\n' "$out" | tail -n 6; rc=1
        fi
    done
    echo "pipeline e2e all: rc $rc"
    exit $rc
fi
seed=""
if [ "$mode" = seed ]; then seed=${2:?usage: run.sh seed <dirty|leftover|nofetch|kitskip|smokefail>}; fi
. "$ROOT/3ds/tests/pipetest/fixture.sh"

CUR=setup
stage() { CUR=$1; }
ok() { echo "stage $CUR: ok"; }
die() { echo "PIPELINE FAIL stage $CUR: $*"; exit 1; }

# the stub of the step seams (post_merge.sh steps 1-4) and of the merge's side jobs
export PM_STEP_GEN="sh 3ds/tools/pm_smoke.sh gen" PM_STEP_PREBUILD="sh 3ds/tools/pm_smoke.sh prebuild" \
       PM_STEP_CHECK="sh 3ds/tools/pm_smoke.sh check" PM_STEP_HOST="sh 3ds/tools/pm_smoke.sh host"
[ "$seed" = smokefail ] && export PM_SMOKE_FAIL=gen
export PIPE_DOCTOR_FREE_KB=99999999 # the disk rule is tested in doctor.sh; the fixture folder is small
cat > "$pt_T/wt_gc_stub.sh" <<'STUB'
#!/bin/sh
# stub for wt_gc.sh --apply --only <row>: removes the row worktree only
row=$3
if [ -d "build3ds/wt/$row" ]; then git worktree remove --force "build3ds/wt/$row"; fi
exit 0
STUB
printf '#!/bin/sh\nexit 0\n' > "$pt_T/pm_queue_stub.sh"
# POST_MERGE of the runner: the kit check (the kit of the worktree is the gitlink of the commit), then the real post_merge.sh
cat > "$pt_T/post_kit.sh" <<'STUB'
#!/bin/sh
g=$(git ls-tree "$1" libs/ctr-devkit | awk '{print $3}'); h=$(git -C libs/ctr-devkit rev-parse HEAD 2>/dev/null)
[ -n "$g" ] && [ "$g" = "$h" ] || { echo "kit stale: gitlink ${g:-none} checkout ${h:-none}"; exit 1; }
exec sh 3ds/tools/post_merge.sh "$@"
STUB
export WT_GC="$pt_T/wt_gc_stub.sh" POSTMERGE_BG="$pt_T/pm_queue_stub.sh" BASE_ADOPT="true"

stage setup
pt_kit_repo "$pt_T/kitsrc" kit1 >/dev/null || die "fixture: kit repo"
M="$pt_T/main"
pt_main "$M" "$pt_T/kitsrc" >/dev/null || die "fixture: main repo"
mkdir -p "$M/build3ds/out" || die "fixture: out folder"
ok

stage wt
(cd "$M" && sh 3ds/tools/wt_new.sh rowA > "$pt_T/wtA.txt" 2>&1) || die "wt_new.sh rowA rc $? (output $pt_T/wtA.txt)"
W="$M/build3ds/wt/rowA"
[ "$(pt_kit_head "$W")" = "$(pt_gitlink "$M")" ] && [ -n "$(pt_gitlink "$M")" ] || die "kit of the new worktree is not the gitlink of main"
printf 'row A\n' > "$W/rowA.txt" && pt_git -C "$W" add rowA.txt && pt_git -C "$W" commit -q -m "row A" || die "commit in the worktree"
KA=$(pt_kit_commit "$W" kitA) || die "kit commit inside the worktree"
[ -n "$KA" ] || die "kit commit has no id"
ok

stage dirty
H0=$(pt_git -C "$M" rev-parse HEAD)
: > "$M/dirty.txt"
(cd "$M" && sh 3ds/tools/merge_row.sh rowA > "$pt_T/mdirty.txt" 2>&1); r=$?
rm -f "$M/dirty.txt"
[ "$r" = 2 ] || die "merge_row on a dirty main: rc $r, want 2 (output $pt_T/mdirty.txt)"
[ "$(pt_git -C "$M" rev-parse HEAD)" = "$H0" ] || die "main moved on a refused merge"
ok

stage lostkit
(cd "$M" && pt_git checkout -q -b rowL && pt_git update-index --cacheinfo 160000,0123456789012345678901234567890123456789,libs/ctr-devkit \
    && pt_git commit -q -m "row L: kit commit in no store" && pt_git checkout -q main) || die "fixture: row L"
(cd "$M" && sh 3ds/tools/merge_row.sh rowL > "$pt_T/mlost.txt" 2>&1); r=$?
[ "$r" = 9 ] || die "merge_row of a lost kit commit: rc $r, want 9 (output $pt_T/mlost.txt)"
pt_git -C "$M" branch -D rowL >/dev/null 2>&1
ok

stage merge
case "$seed" in
    dirty) : > "$M/dirty.txt" ;;
    leftover) printf 'seeded\n' > "$M/build3ds/out/postmerge_FAIL.txt" ;;
    nofetch) sed -i '/fetch -q "\$wgd"/d' "$M/3ds/tools/merge_row.sh" && pt_git -C "$M" commit -q -am "seed nofetch" || die "fixture: seed nofetch" ;;
esac
(cd "$M" && sh 3ds/tools/merge_row.sh rowA > "$pt_T/merge.txt" 2>&1); r=$?
[ "$r" = 0 ] || die "merge_row rowA rc $r (output $pt_T/merge.txt)"
[ "$(pt_kit_head "$M")" = "$(pt_gitlink "$M")" ] || die "main kit folder is not at the gitlink of main HEAD after the merge"
[ "$(pt_kit_head "$M")" = "$KA" ] || die "main kit folder is not the row kit commit $KA"
pt_git -C "$M/libs/ctr-devkit" cat-file -e "$KA" || die "kit commit $KA is not in main's store after the merge"
ok

stage failfile
printf 'seeded for failfile\n' > "$M/build3ds/out/postmerge_FAIL.txt"
(cd "$M" && sh 3ds/tools/wt_new.sh rowB > "$pt_T/wtB.txt" 2>&1) || die "wt_new.sh rowB rc $?: $(tr '\n' ' ' < "$pt_T/wtB.txt" | cut -c1-400)"
printf 'row B\n' > "$M/build3ds/wt/rowB/rowB.txt" && pt_git -C "$M/build3ds/wt/rowB" add rowB.txt && pt_git -C "$M/build3ds/wt/rowB" commit -q -m "row B" || die "commit row B"
(cd "$M" && sh 3ds/tools/merge_row.sh rowB > "$pt_T/mfail.txt" 2>&1); r=$?
[ "$r" = 8 ] || die "merge_row with a FAIL file: rc $r, want 8 (output $pt_T/mfail.txt)"
rm -f "$M/build3ds/out/postmerge_FAIL.txt"
(cd "$M" && sh 3ds/tools/merge_row.sh rowB > "$pt_T/mfail2.txt" 2>&1); r=$?
[ "$r" = 0 ] || die "merge_row after the FAIL file is removed: rc $r (output $pt_T/mfail2.txt)"
ok

stage runner
case "$seed" in
    kitskip) sed -i 's/git -C "\$K" checkout -q -f --detach "\$ksha" || return 20/true/' "$M/3ds/tools/postmerge_bg.sh" && pt_git -C "$M" commit -q -am "seed kitskip" || die "fixture: seed kitskip" ;;
esac
CA=$(pt_git -C "$M" rev-parse HEAD)
CB=$(pt_kit_commit "$M" kitB) || die "fixture: kit commit B on main"
CB=$(pt_git -C "$M" rev-parse HEAD)
rm -rf "$M/build3ds/wt/postmerge"
mkdir -p "$M/build3ds/out/postmerge_q" || die "fixture: queue"
echo "$CA" > "$M/build3ds/out/postmerge_q/001.job"; echo "$CB" > "$M/build3ds/out/postmerge_q/002.job"
(cd "$M" && POST_MERGE="$pt_T/post_kit.sh" sh 3ds/tools/postmerge_bg.sh --run > "$pt_T/runner.txt" 2>&1); r=$?
sA=$(pt_git -C "$M" rev-parse --short "$CA"); sB=$(pt_git -C "$M" rev-parse --short "$CB")
[ "$r" = 0 ] || die "postmerge_bg.sh --run rc $r (output $pt_T/runner.txt)"
grep -q "rc 0 " "$M/build3ds/out/post_merge_$sA.done" 2>/dev/null || die "fresh-worktree job $sA did not pass: $(tr '\n' ' ' < "$M/build3ds/wt/postmerge/build3ds/out/post_smoke.txt" 2>/dev/null | tail -c 400)"
grep -q "rc 0 " "$M/build3ds/out/post_merge_$sB.done" 2>/dev/null || die "reused-worktree job $sB did not pass (done file $M/build3ds/out/post_merge_$sB.done)"
[ "$(pt_kit_head "$M/build3ds/wt/postmerge")" = "$(pt_gitlink "$M" "$CB")" ] || die "kit of the postmerge worktree is not the gitlink of $sB"
for st in gen prebuild check host; do
    grep -q "pm_smoke $st " "$M/build3ds/wt/postmerge/build3ds/out/pm_steps.log" 2>/dev/null \
        || die "step $st of post_merge.sh did not run (log $M/build3ds/wt/postmerge/build3ds/out/pm_steps.log)"
done
[ ! -f "$M/build3ds/out/postmerge_FAIL.txt" ] || die "postmerge_FAIL.txt written by a passing run"
ok

echo "pipeline e2e ok: seed ${seed:-none}"
exit 0
