#!/bin/sh
# PIPETEST pipeline e2e (ws_PIPETEST): the REAL scripts in the real order against a temp fixture repo with a kit submodule
# (3ds/tests/pipetest/fixture.sh). Run from the repo root (git on the host; the host image has no git):
#   sh 3ds/tests/pipeline/run.sh          real: e2e plus the docker tests (artcache, cachekey, buildcount); each stage prints "stage <name>: ok"
#   sh 3ds/tests/pipeline/run.sh seed <name>   the real run with one seeded fault; it must fail at the named stage
#   sh 3ds/tests/pipeline/run.sh e2e      the fixture run only (no docker build; the gate tests stage)
#   sh 3ds/tests/pipeline/run.sh all      the e2e run, then every seed (each must fail at its stage; no docker build)
# Seeds added for past failures: stale (gc_ok accepts an entry without the hash check: cache), otherkit (the kit blobs of the key come
# from the kit folder, not the gitlink commit: key). Kit only in a worktree store (merge).
# Stages: wt (wt_new.sh row, commit, kit commit in the worktree), dirty (merge_row refuses a dirty main, rc 2), lostkit
# (merge_row refuses a row whose kit gitlink is in no store, rc 9), merge (merge_row merges; main's kit = the row kit).
# Seeds: dirty (stage merge), brokenfixture (a gate that skips the fixture check accepts a broken row), nokitmain (lostkit),
# stale, otherkit (see below). The fetch seed (nofetch) went with the fetch step of merge_row.sh (PIPE4).
set -u
ROOT=$(git rev-parse --show-toplevel) || exit 2
cd "$ROOT" || exit 2
self="$ROOT/3ds/tests/pipeline/run.sh"

mode=${1:-real}
# PIPE11b: real = e2e + the docker builds (artcache, cachekey, buildcount); e2e = the fixture run only (the gate tests stage: the gate build covers the real build)
if [ "$mode" = all ]; then
    # PIPE6: the real run and every seed run in parallel (xargs -P 13, not the cpu pool: a test grant would wait behind
    # build jobs of class build). Each run has its own fixture (pt_T); each writes its output and rc to one file.
    rc=0
    od=$(mktemp -d) || exit 2
    export self od
    { echo e2e; for s in dirty:merge brokenfixture:brokenfixture nokitmain:lostkit stale:cache otherkit:key wtgc:wtgc setE:hostrun norc:hostrun nopre:preload unitfail:unitfail; do echo "${s%%:*}"; done; } \
        | xargs -P 13 -I{} sh -c 'if [ "$1" = e2e ]; then sh "$self" e2e > "$od/$1.out" 2>&1; else sh "$self" seed "$1" > "$od/$1.out" 2>&1; fi; echo $? > "$od/$1.rc"' _ {}
    r=$(cat "$od/e2e.rc" 2>/dev/null); if [ "$r" = 0 ]; then echo "pipeline e2e run: ok"; else echo "pipeline e2e run: rc ${r:-none}"; tail -n 6 "$od/e2e.out"; rc=1; fi
    nseed=0; ncaught=0
    for s in dirty:merge brokenfixture:brokenfixture nokitmain:lostkit stale:cache otherkit:key wtgc:wtgc setE:hostrun norc:hostrun nopre:preload unitfail:unitfail; do
        n=${s%%:*}; st=${s#*:}; nseed=$((nseed + 1))
        out=$(cat "$od/$n.out" 2>/dev/null); r=$(cat "$od/$n.rc" 2>/dev/null)
        if [ "$r" -ne 0 ] 2>/dev/null && printf '%s\n' "$out" | grep -q "^PIPELINE FAIL stage $st:"; then
            echo "seed $n: caught at stage $st"; ncaught=$((ncaught + 1))
        else
            echo "seed $n: NOT caught at stage $st (rc ${r:-none})"; printf '%s\n' "$out" | tail -n 6; rc=1
        fi
    done
    rm -rf "$od"
    echo "pipeline e2e all: rc $rc ($ncaught of $nseed seeds caught)"
    exit $rc
fi
# PIPE9: the artifact store (one build per tree): a fake build counts its calls (3ds/tests/artcache/run.sh)
if [ "$mode" = real ]; then sh "$ROOT/3ds/tests/artcache/run.sh" > "$ROOT/build3ds/out/artcache.txt" 2>&1 || { echo "PIPELINE FAIL stage artcache: see build3ds/out/artcache.txt"; tail -n 5 "$ROOT/build3ds/out/artcache.txt"; exit 1; }; echo "stage artcache: ok"; fi
# PIPE11: two worktrees of one commit give one artifact key (a docker build of the image: real mode only)
if [ "$mode" = real ]; then sh "$ROOT/3ds/tests/cachekey/run.sh" > "$ROOT/build3ds/out/cachekey.txt" 2>&1 || { echo "PIPELINE FAIL stage cachekey: see build3ds/out/cachekey.txt"; tail -n 5 "$ROOT/build3ds/out/cachekey.txt"; exit 1; }; echo "stage cachekey: ok"; fi
# PIPE11: an unchanged tree runs no step; a one-line change runs one object, the link and the pack (3ds/tests/buildcount)
if [ "$mode" = real ]; then sh "$ROOT/3ds/tests/buildcount/run.sh" > "$ROOT/build3ds/out/buildcount.txt" 2>&1 || { echo "PIPELINE FAIL stage buildcount: see build3ds/out/buildcount.txt"; tail -n 5 "$ROOT/build3ds/out/buildcount.txt"; exit 1; }; echo "stage buildcount: ok"; fi
seed=""
if [ "$mode" = seed ]; then seed=${2:?usage: run.sh seed <dirty|brokenfixture|stale|otherkit|wtgc|setE|norc|nopre>}; fi
. "$ROOT/3ds/tests/pipetest/fixture.sh"

CUR=setup
stage() { CUR=$1; }
ok() { echo "stage $CUR: ok"; }
die() { echo "PIPELINE FAIL stage $CUR: $*"; exit 1; }

# FASTGATE: the merge gate (merge_row.sh step 4c) runs stubs here: build, c0gate (all 0), host units
export PM_FG_BUILD="true" PM_FG_C0="echo c0gate calls 0 interp 0 state 0" PM_FG_HOST="true" PM_FG_TESTS="true"
export PIPE_DOCTOR_FREE_KB=99999999 # the disk rule is tested in doctor.sh; the fixture folder is small
cat > "$pt_T/wt_gc_stub.sh" <<'STUB'
#!/bin/sh
# stub for wt_gc.sh --apply --only <row>: removes the row worktree only
row=$3
if [ -d "build3ds/wt/$row" ]; then git worktree remove --force "build3ds/wt/$row"; fi
exit 0
STUB
export WT_GC="$pt_T/wt_gc_stub.sh" BASE_ADOPT="true"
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
KA=$(pt_kit_land "$M" kitA) || die "kit commit on the kit main"
[ -n "$KA" ] || die "kit commit has no id"
pt_git -C "$W" update-index --cacheinfo "160000,$KA,libs/ctr-devkit" && pt_git -C "$W" commit -q -m "row A: kit gitlink" || die "row A gitlink"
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
case "$seed" in
    nokitmain) sed -i '/merge-base --is-ancestor/,/exit 9; }/d' "$M/3ds/tools/merge_row.sh" && pt_git -C "$M" commit -q -am "seed nokitmain" || die "fixture: seed nokitmain" ;;
esac
(cd "$M" && sh 3ds/tools/merge_row.sh rowL > "$pt_T/mlost.txt" 2>&1); r=$?
[ "$r" = 9 ] || die "merge_row of a lost kit commit: rc $r, want 9 (output $pt_T/mlost.txt)"
pt_git -C "$M" branch -D rowL >/dev/null 2>&1
# PIPE4 C: a kit commit in the store that is not on the kit main is refused too (rc 9, one message)
KK=$(pt_git -C "$M/libs/ctr-devkit" rev-parse HEAD) || die "fixture: kit head"
pt_git -C "$M/libs/ctr-devkit" checkout -q --detach && printf 'off main\n' > "$M/libs/ctr-devkit/off.txt" && pt_git -C "$M/libs/ctr-devkit" add off.txt && pt_git -C "$M/libs/ctr-devkit" commit -q -m "off main" || die "fixture: off-main kit commit"
KN=$(pt_git -C "$M/libs/ctr-devkit" rev-parse HEAD)
pt_git -C "$M/libs/ctr-devkit" checkout -q --detach "$KK" || die "fixture: kit back to the gitlink"
(cd "$M" && pt_git checkout -q -b rowN && pt_git update-index --cacheinfo "160000,$KN,libs/ctr-devkit" && pt_git commit -q -m "row N: kit off main" && pt_git checkout -q main) || die "fixture: row N"
(cd "$M" && sh 3ds/tools/merge_row.sh rowN > "$pt_T/moff.txt" 2>&1); r=$?
[ "$r" = 9 ] && grep -q "not on the kit main" "$pt_T/moff.txt" || die "merge_row of a kit commit off the kit main: rc $r, want 9 (output $pt_T/moff.txt)"
pt_git -C "$M" branch -D rowN >/dev/null 2>&1
ok

stage merge
case "$seed" in
    dirty) : > "$M/dirty.txt" ;;
esac
(cd "$M" && sh 3ds/tools/merge_row.sh rowA > "$pt_T/merge.txt" 2>&1); r=$?
[ "$r" = 0 ] || die "merge_row rowA rc $r (output $pt_T/merge.txt)"
[ "$(pt_kit_head "$M")" = "$(pt_gitlink "$M")" ] || die "main kit folder is not at the gitlink of main HEAD after the merge"
[ "$(pt_kit_head "$M")" = "$KA" ] || die "main kit folder is not the row kit commit $KA"
pt_git -C "$M/libs/ctr-devkit" cat-file -e "$KA" || die "kit commit $KA is not in main's store after the merge"
ok

stage gatekit
# PIPE11b: the gate worktree has the kit checked out at the gitlink of the merged commit (merge_row.sh step 3, the local URL
# init): the key of the gate build reads the kit blobs of that commit, so it equals main's key. The stub build records the kit HEAD.
(cd "$M" && pt_git checkout -q -b rowK main && printf 'row K\n' > rowK.txt && pt_git add rowK.txt && pt_git commit -q -m "row K" && pt_git checkout -q main) || die "fixture: row K"
(cd "$M" && PM_FG_BUILD="git -C libs/ctr-devkit rev-parse HEAD > '$pt_T/gatekit.txt'" sh 3ds/tools/merge_row.sh rowK > "$pt_T/mkit.txt" 2>&1); r=$?
[ "$r" = 0 ] || die "merge_row rowK rc $r (output $pt_T/mkit.txt)"
[ "$(cat "$pt_T/gatekit.txt" 2>/dev/null)" = "$(pt_gitlink "$M")" ] || die "the gate kit checkout is not the gitlink of main: $(cat "$pt_T/gatekit.txt" 2>/dev/null) vs $(pt_gitlink "$M")"
ok

stage gatefail
# FASTGATE: a failing gate (the host units, seeded by PM_FG_HOST=false) resets main to its pre-merge HEAD and refuses (rc 11)
H1=$(pt_git -C "$M" rev-parse HEAD)
(cd "$M" && pt_git checkout -q -b rowG main && printf 'row G\n' > rowG.txt && pt_git add rowG.txt && pt_git commit -q -m "row G" && pt_git checkout -q main) || die "fixture: row G"
(cd "$M" && PM_FG_HOST=false sh 3ds/tools/merge_row.sh rowG > "$pt_T/mgate.txt" 2>&1); r=$?
[ "$r" = 11 ] || die "merge_row with a failing gate: rc $r, want 11 (output $pt_T/mgate.txt)"
[ "$(pt_git -C "$M" rev-parse HEAD)" = "$H1" ] || die "main not reset to its pre-merge HEAD after a failing gate"
[ ! -e "$M/rowG.txt" ] || die "row G file on main after a failing gate"
ok

stage brokenfixture
# PIPE3 S2: the gate runs the fixture check on the merged tree. A row whose tool calls a script that no tracked file holds
# (the ASSETGIT break: wt_new.sh called game_local.sh, a hand-list fixture lacked it) is refused: rc 11, main unchanged.
# The control row (tool and helper both tracked) merges. Seed brokenfixture: a gate whose tests step accepts anything.
cat > "$pt_T/fixcheck.sh" <<'STUB'
#!/bin/sh
# the fixture check of the merged tree: every tracked tool is copied, then the caller tool must run
. 3ds/tests/lib/fixture_tools.sh
d=$(mktemp -d) || exit 1
git init -q "$d" && fx_copy_tools . "$d" && sh "$d/3ds/tools/fx_caller.sh" > /dev/null 2>&1; r=$?
rm -rf "$d"; exit $r
STUB
mkrow() { # <row> <with helper 0|1>
    (cd "$M" && pt_git checkout -q -b "$1" main && mkdir -p 3ds/tests/lib && cp "$ROOT/3ds/tests/lib/fixture_tools.sh" 3ds/tests/lib/ \
        && cp "$pt_T/fixcheck.sh" 3ds/tests/fixcheck.sh && printf '#!/bin/sh\nsh "$(dirname "$0")/fx_helper.sh"\n' > 3ds/tools/fx_caller.sh \
        && { [ "$2" = 0 ] || printf '#!/bin/sh\nexit 0\n' > 3ds/tools/fx_helper.sh; } \
        && pt_git add -A && pt_git commit -q -m "row $1" && pt_git checkout -q main) || die "fixture: row $1"
}
FT="sh 3ds/tests/fixcheck.sh"; [ "$seed" = brokenfixture ] && FT=true
H2=$(pt_git -C "$M" rev-parse HEAD)
mkrow rowBF 0
(cd "$M" && PM_FG_TESTS="$FT" sh 3ds/tools/merge_row.sh rowBF > "$pt_T/mbf.txt" 2>&1); r=$?
[ "$r" = 11 ] || die "merge_row accepted a row with a tool that calls a missing script: rc $r, want 11 (output $pt_T/mbf.txt)"
[ "$(pt_git -C "$M" rev-parse HEAD)" = "$H2" ] || die "main not reset after the broken fixture row"
mkrow rowGF 1
(cd "$M" && PM_FG_TESTS="$FT" sh 3ds/tools/merge_row.sh rowGF > "$pt_T/mgf.txt" 2>&1); r=$?
[ "$r" = 0 ] || die "merge_row refused the control row: rc $r (output $pt_T/mgf.txt)"
ok

stage gatescope
# PIPE3 S2 scope: the gate runs the pipeline tests and kitguard only when the merge changes a tool, a test, the kit, build.sh or docker.
# A src-only merge writes the build, c0gate, host outputs only; a tools merge also writes merge_fg_tests_<row>.txt (build3ds/out).
scope_row() { # <row> <file>
    (cd "$M" && pt_git checkout -q -b "$1" main && mkdir -p "$(dirname "$2")" && printf 'scope\n' > "$2" && pt_git add -A && pt_git commit -q -m "$1" && pt_git checkout -q main) || die "fixture: $1"
}
scope_row rowSRC 3ds/src/scope_one.c
(cd "$M" && sh 3ds/tools/merge_row.sh rowSRC > "$pt_T/mscope_src.txt" 2>&1); r=$?
[ "$r" = 0 ] || die "merge_row of a src-only row: rc $r (output $pt_T/mscope_src.txt)"
[ -f "$M/build3ds/out/merge_fg_host_rowSRC.txt" ] && [ ! -e "$M/build3ds/out/merge_fg_tests_rowSRC.txt" ] || die "src-only merge ran the tests stage"
scope_row rowTOOL 3ds/tools/scope_one.sh
(cd "$M" && sh 3ds/tools/merge_row.sh rowTOOL > "$pt_T/mscope_tool.txt" 2>&1); r=$?
[ "$r" = 0 ] || die "merge_row of a tools row: rc $r (output $pt_T/mscope_tool.txt)"
[ -f "$M/build3ds/out/merge_fg_tests_rowTOOL.txt" ] || die "tools merge did not run the tests stage"
ok

stage revs
# two main commits with different kit gitlinks: CA (before kit B), CB (kit B on main)
CA=$(pt_git -C "$M" rev-parse HEAD)
CB=$(pt_kit_commit "$M" kitB) || die "fixture: kit commit B on main"
CB=$(pt_git -C "$M" rev-parse HEAD)
ok

stage cache
GCS="$pt_T/gencache_run.sh"
if [ "$seed" = stale ]; then
    { cat "$ROOT/3ds/tools/gencache.sh"; echo 'gc_ok() { [ -d "$1" ]; }'; } > "$GCS"
else
    cp "$ROOT/3ds/tools/gencache.sh" "$GCS"
fi
export GENCACHE_DIR="$pt_T/gc"
# TESTFIX: this stage stores its own entry; gc_put writes nothing under PM_CACHE=off (a cold run). The stage runs with the cache on
# and the run's value is put back after it.
PM_CACHE_RUN=${PM_CACHE:-on}; PM_CACHE=on; export PM_CACHE
printf 'cache payload\n' > "$pt_T/cf1.txt"
( . "$GCS"; gc_put g K1 f.txt:"$pt_T/cf1.txt" ) || die "gc_put of a cache entry"
dk=$( . "$GCS"; gc_dir g K1 )
printf 'corrupt\n' > "$dk/f.txt"
( . "$GCS"; gc_get g K1 f.txt:"$pt_T/cf2.txt" ) 2>/dev/null; r=$?
[ "$r" = 1 ] || die "a stale cache entry (content differs from out.sha1) is a hit (rc $r)"
[ ! -d "$dk" ] || die "a stale cache entry was not removed"
PM_CACHE=$PM_CACHE_RUN; export PM_CACHE
ok

stage key
# the key of a commit reads the kit blobs of its gitlink commit (not the kit folder, which may hold a newer kit)
want=$(pt_git -C "$M/libs/ctr-devkit" ls-tree "$(pt_gitlink "$M" "$CA")" kit.txt | awk '{print $3}')
[ -n "$want" ] || die "fixture: no kit.txt blob at the gitlink of the older commit"
BKDIR="$pt_T/bkdir"; mkdir -p "$BKDIR" && cp "$ROOT"/3ds/tools/*.py "$BKDIR/" || die "fixture: key tools"
if [ "$seed" = otherkit ]; then
    sed 's/tree = gl\[2\] if len(gl) > 2 and gl\[1\] == "commit" else "HEAD"/tree = "HEAD"/' "$ROOT/3ds/tools/build_key.py" > "$BKDIR/build_key.py"
else
    cp "$ROOT/3ds/tools/build_key.py" "$BKDIR/build_key.py"
fi
got=$(cd "$M" && PM_BUILD_REV="$CA" python3 -c "
import sys; sys.path.insert(0, '$BKDIR'); import build_key as b
print('\n'.join(b.in_manifest(['libs/ctr-devkit/kit.txt'])))" 2>&1)
printf '%s\n' "$got" | grep -q "b:$want" || die "the key of $(pt_git -C "$M" rev-parse --short "$CA") has no kit blob b:$want: $(printf '%s' "$got" | tr "\n" " " | tail -c 400)"
ok

stage wtgc
# wt_gc.sh (real, copied into the fixture): an unmerged row (commit not in main) is kept although its .wt_keep is there; a merged
# row is removed. The tool's dry run does not change the folder; --apply does.
[ -f "$M/3ds/tools/wt_gc.sh" ] || die "fixture: wt_gc (pt_main copies every tracked tool, FIXTOOLS)"
if [ "$seed" = wtgc ]; then
    sed -i 's/if \[ "\$b" != DETACHED \] \&\& ! git merge-base/if false \&\& ! git merge-base/' "$M/3ds/tools/wt_gc.sh" && pt_git -C "$M" commit -q -am "seed wtgc" || die "fixture: seed wtgc"
fi
(cd "$M" && sh 3ds/tools/wt_new.sh gcA > "$pt_T/wtgcA.txt" 2>&1) || die "wt_new gcA"
printf 'unmerged\n' > "$M/build3ds/wt/gcA/gcA.txt" && pt_git -C "$M/build3ds/wt/gcA" add gcA.txt && pt_git -C "$M/build3ds/wt/gcA" commit -q -m "gcA" || die "commit gcA"
(cd "$M" && sh 3ds/tools/wt_new.sh gcM > "$pt_T/wtgcM.txt" 2>&1) || die "wt_new gcM"
printf 'merged\n' > "$M/build3ds/wt/gcM/gcM.txt" && pt_git -C "$M/build3ds/wt/gcM" add gcM.txt && pt_git -C "$M/build3ds/wt/gcM" commit -q -m "gcM" || die "commit gcM"
pt_git -C "$M" merge -q --no-ff -m "merge gcM" gcM || die "fixture: merge gcM into main"
rm -f "$M/build3ds/wt/gcA/.wt_keep" # the unmerged-branch guard is under test (.wt_keep would keep gcA anyway)
(cd "$M" && sh 3ds/tools/wt_gc.sh --apply > "$pt_T/wtgc_out.txt" 2>&1) || die "wt_gc.sh --apply rc $?"
[ -d "$M/build3ds/wt/gcA" ] && pt_git -C "$M" rev-parse --verify -q gcA >/dev/null; ka=$?
[ "$ka" = 0 ] || die "wt_gc removed an unmerged row gcA (or its branch) (output $pt_T/wtgc_out.txt)"
[ -d "$M/build3ds/wt/gcA" ] || die "wt_gc removed the worktree of unmerged row gcA"
[ ! -d "$M/build3ds/wt/gcM" ] || die "wt_gc kept the worktree of merged row gcM (output $pt_T/wtgc_out.txt)"
ok

stage hostrun
# hostd_unit.sh (the container loop of nd_host_test.sh): a unit that exits 1 at its first guard, a unit killed by the cap (rc 124),
# a passing unit, two runs in parallel with their own folders; the report prints no cp error and names each failed unit.
HU="$ROOT/3ds/tools/hostd_unit.sh"
case "$seed" in
    setE) sed -e '2i set -e' -e 's/ || ur=\$?//' "$HU" > "$pt_T/hostd_seed.sh"; HU="$pt_T/hostd_seed.sh" ;;
    norc) sed '/echo "\$ur" > "\$hd\/\$n.rc"/d' "$HU" > "$pt_T/hostd_seed.sh"; HU="$pt_T/hostd_seed.sh" ;;
esac
U="$pt_T/units"; mkdir -p "$U"
printf 'echo pass\nexit 0\n' > "$U/pass.sh"
printf 'echo first guard failed\nexit 1\n' > "$U/guard.sh"
printf 'sleep 3\n' > "$U/slow.sh" # killed by HOSTD_CAP=1 (rc 124); 3 s is above the cap
LST="$pt_T/hd_list.txt"; printf '%s\n' "$U/pass.sh" "$U/guard.sh" "$U/slow.sh" > "$LST"
for run in A B; do
    mkdir -p "$pt_T/hd$run"
    for u in pass guard slow; do HOSTD_CAP=1 sh "$HU" run "$U/$u.sh" "$pt_T/hd$run" "$(echo "$U/$u.sh" | tr / _)" & done
done
wait
for run in A B; do
    hd="$pt_T/hd$run"
    g=$(echo "$U/guard.sh" | tr / _); sl=$(echo "$U/slow.sh" | tr / _); pa=$(echo "$U/pass.sh" | tr / _)
    [ "$(cat "$hd/$pa.rc" 2>/dev/null)" = 0 ] || die "run $run: the passing unit has no rc 0 (rc file $hd/$pa.rc)"
    [ "$(cat "$hd/$g.rc" 2>/dev/null)" = 1 ] || die "run $run: the unit that exits at its first guard has no rc 1 (rc file $hd/$g.rc, $(ls "$hd" | tr '\n' ' '))"
    [ "$(cat "$hd/$sl.rc" 2>/dev/null)" = 124 ] || die "run $run: the unit killed by the cap has no rc 124 (rc $(cat "$hd/$sl.rc" 2>/dev/null))"
    grep -q "first guard failed" "$hd/$g.log" || die "run $run: the log of the first-guard unit is missing"
done
out=$(sh "$HU" report "$pt_T/hdA" "$LST" 2>&1); r=$?
[ "$r" = 1 ] || die "report rc $r, want 1 (a unit failed)"
printf '%s\n' "$out" | grep -q "^host.d FAILED: $U/guard.sh (rc 1)" || die "report does not name the first-guard unit"
printf '%s\n' "$out" | grep -q "^host.d FAILED: $U/slow.sh (rc 124)" || die "report does not name the capped unit"
printf '%s\n' "$out" | grep -qi "cp:" && die "report printed a cp error"
rm -f "$pt_T/hdA/$(echo "$U/pass.sh" | tr / _).rc"
out=$(sh "$HU" report "$pt_T/hdA" "$LST" 2>&1)
printf '%s\n' "$out" | grep -q "^host.d FAILED: $U/pass.sh (rc missing)" || die "a missing .rc is not a fail line naming the unit"
ok

stage preload
# PRELOAD (PIPE2 rule 4): a unit log with a "cannot be preloaded" line (the trace shim was missing: no read trace, or a ccache
# entry that replays the line) must give the unit rc 1 in host_sched.py; a clean unit stays rc 0. Seed nopre: the check is cut out.
HS="$ROOT/3ds/tools/host_sched.py"
[ "$seed" = nopre ] && { python3 - "$HS" "$pt_T/hs_seed.py" <<'PYEOF'
import sys, re
s = open(sys.argv[1]).read()
s = s.replace('"cannot be preloaded" in', 'False and "cannot be preloaded" in')
open(sys.argv[2], "w").write(s)
PYEOF
HS="$pt_T/hs_seed.py"; }
P="$pt_T/pre"; mkdir -p "$P/out"
printf 'echo clean\n' > "$P/clean.sh"
printf 'echo "ERROR: ld.so: object x from LD_PRELOAD cannot be preloaded (cannot open shared object file): ignored." >&2\n' > "$P/bad.sh"
printf '%s\n%s\n' "$P/clean.sh" "$P/bad.sh" > "$P/run.txt"; : > "$P/tok.txt"; : > "$P/times.txt"
# the runner stub has no shim (the host has none): it runs the unit and writes rc and s, as hostd_unit.sh does
printf 'ur=0; sh "$2" < /dev/null > "$3/$4.log" 2>&1 || ur=$?; echo $ur > "$3/$4.rc"; echo 0 > "$3/$4.s"\n' > "$P/runner.sh"
PM_HOSTD_UNIT="$P/runner.sh" PM_HOST_TIMES="$P/times.txt" PM_HOST_JOBS=2 python3 "$HS" "$P/run.txt" "$P/tok.txt" "$P/out" > /dev/null 2>&1
cl=$(echo "$P/clean.sh" | tr / _); bd=$(echo "$P/bad.sh" | tr / _)
[ "$(cat "$P/out/$cl.rc" 2>/dev/null)" = 0 ] || die "a clean unit has no rc 0"
[ "$(cat "$P/out/$bd.rc" 2>/dev/null)" = 1 ] || die "a unit log with a cannot-be-preloaded line does not fail (rc $(cat "$P/out/$bd.rc" 2>/dev/null))"
ok

stage unitfail
# UNITFAIL (HOSTFAIL1): a failing unit must fail the container verdict (hostd_unit.sh verdict: rc 1, "HOST VERDICT FAIL"), and a log
# with a "host.d FAILED" line (a unit that ran, or a replayed hit's stored output) must fail logfail. A passing set stays rc 0.
# Seed unitfail: the verdict ignores the unit rc, so it passes a failing unit and the check fails.
UH="$ROOT/3ds/tools/hostd_unit.sh"
[ "$seed" = unitfail ] && { sed 's/\[ "\$r" = 0 \] ||/true ||/' "$UH" > "$pt_T/hostd_verdict_seed.sh"; UH="$pt_T/hostd_verdict_seed.sh"; }
UF="$pt_T/unitfail"; mkdir -p "$UF/hd" "$UF/bad"
printf 'echo always fails\nexit 1\n' > "$UF/bad/fail.sh"; printf 'echo ok\nexit 0\n' > "$UF/bad/pass.sh"
for u in fail pass; do HOSTD_CAP=5 sh "$ROOT/3ds/tools/hostd_unit.sh" run "$UF/bad/$u.sh" "$UF/hd" "$(echo "$UF/bad/$u.sh" | tr / _)"; done
printf '%s\n' "$UF/bad/fail.sh" "$UF/bad/pass.sh" > "$UF/list.txt"
out=$(sh "$UH" report "$UF/hd" "$UF/list.txt" 2>&1); printf '%s\n' "$out" > "$UF/report.txt"
sh "$UH" verdict "$UF/hd" "$UF/list.txt"  > "$UF/verdict.txt" 2>&1; vr=$?
[ "$vr" = 1 ] || die "verdict rc $vr for a failing unit, want 1 (output $UF/verdict.txt)"
grep -q "HOST VERDICT FAIL" "$UF/verdict.txt" || die "verdict prints no FAIL line"
printf 'ND HOST TESTS PASS\nhost.d FAILED: %s (rc 1)\n' "$UF/bad/fail.sh" > "$UF/log_bad.txt"
sh "$UH" logfail "$UF/log_bad.txt" && die "logfail passes a log with a host.d FAILED line"
printf 'host.d: x\nHOSTD x 0 s\n' > "$UF/log_ok.txt"
sh "$UH" logfail "$UF/log_ok.txt" || die "logfail fails a clean log"
ok

echo "pipeline e2e ok: seed ${seed:-none}"
exit 0
