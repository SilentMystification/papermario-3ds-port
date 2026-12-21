#!/bin/sh
# POSTMERGE (MAINBIN, POSTASYNC): the post-merge check of one main commit (cache safety rule 5, docs/handoff/plan_buildspeed.md).
# 3ds/tools/postmerge_bg.sh runs it detached in the worktree build3ds/wt/postmerge (checked out at the commit), never in the
# main folder:  sh 3ds/tools/post_merge.sh <commit> <cold 0|1> <shots 0|1>
# 1 (cold audit only): cachecheck of the generator cache and the gconv object cache (the generators run cold and compare with
# their entries). 2 (every commit): the base build of <commit> goes into the basebin store, so a row started from it finds its
# base built. 3: basebin cachecheck. Every commit: entries whose content key changed are removed. cold 1: a cold build
# (PM_CACHE=off: no cache, no ccache, new build dir, new asset volume) of <commit> must equal its entry byte for byte.
# shots 1: one stored bench runs again and its shots must equal the stored ones. 4 (every commit): the full host test set.
# It commits nothing (postmerge_bg.sh moves the new runs.jsonl lines to the main folder). Exit 0 when all pass, else the step.
# RULE (BUILDCACHE): the cold audit (step 1 cold part and the cold build of step 3) is NOT run on every merge. It is due when the
# day (build3ds/coldaudit/stamp.txt, main folder) differs from the day of the last passing audit, or when the cache input id
# changes (the git tree ids of 3ds/build.sh, 3ds/tools, docker and 3ds/CMakeLists.txt, the 3ds/*.cmake files, and the ids of the
# host and build images). A cold argument 1 means "the audit may run": it runs only when due, else "audit not due" is printed
# and the warm checks run. A passing audit writes the stamp. Proof unchanged: the audit compares every cold byte, and a warm
# entry is still checked on each use (gencache gc_ok, basebin check).
# PIPETEST seams: PM_STEP_GEN, PM_STEP_PREBUILD, PM_STEP_CHECK, PM_STEP_HOST replace the command of steps 1, 2, 3 and 4 (a shell
# command line, run with sh -c; unset: the real command). --smoke <commit>: the same four steps on stubs (3ds/tools/pm_smoke.sh),
# in seconds: postmerge_bg.sh runs it before the long check, so a pipeline fault shows at once. Smoke also runs the pipeline e2e.
smoke=0
if [ "${1:-}" = --smoke ]; then smoke=1; shift; fi
cd "$(git rev-parse --show-toplevel)" || exit 9
c=${1:?usage: sh 3ds/tools/post_merge.sh [--smoke] <commit> <cold 0|1> <shots 0|1>}; cold=${2:-1}; shots=${3:-1}
PY=python; command -v py >/dev/null 2>&1 && PY="py -3"
# PIPETEST: the pipeline invariants first (3ds/tools/pipe_doctor.sh): a broken one stops the check at once, in seconds (rc 6)
echo "post_merge 0: pipe doctor"
sh 3ds/tools/pipe_doctor.sh || exit 6
# PIPETEST: smoke runs the pipeline e2e (3ds/tests/pipeline/run.sh, real order on a fixture repo; seconds) first: rc 5
if [ "$smoke" = 1 ] && [ "${PM_SMOKE_E2E:-1}" = 1 ]; then echo "post_merge 0b: pipeline e2e"; sh 3ds/tests/pipeline/run.sh > build3ds/out/pm_e2e.txt 2>&1 || { tail -n 5 build3ds/out/pm_e2e.txt; exit 5; }; fi
export PM_ROW=POSTMERGE PM_LANE=postmerge
export PM_BUILD_CAP=${PM_BUILD_CAP:-1800} # the cold build has no ccache (FACT 540 s, MAINBIN): above the 600 s default cap
MAINR=$(cd "$(git rev-parse --git-common-dir)/.." && pwd)
AUD=$MAINR/build3ds/coldaudit; STAMP=$AUD/stamp.txt
# cid: the cache input id of <commit> (tree and blob ids, not paths or times) and the image ids of this host.
cid=$( { for p in 3ds/build.sh 3ds/tools docker 3ds/CMakeLists.txt; do git rev-parse -q --verify "$c:$p"; done
         git ls-tree "$c" 3ds/ | awk -F'\t' '$2 ~ /\.cmake$/ {print $1}' ; \
         docker image inspect -f '{{.Id}}' pm3ds-host:1 pm3ds-build:1 2>/dev/null; } | sha1sum | cut -c1-40)
today=$(date +%Y-%m-%d)
due=0; sd=; sk=
if [ "$cold" = 1 ]; then
    read sd sk < "$STAMP" 2>/dev/null || { sd=; sk=; }
    if [ "$sd" = "$today" ] && [ "$sk" = "$cid" ]; then due=0; else due=1; fi
fi
if [ "$smoke" = 1 ]; then
    PM_STEP_GEN="sh 3ds/tools/pm_smoke.sh gen $c"; PM_STEP_PREBUILD="sh 3ds/tools/pm_smoke.sh prebuild $c"
    PM_STEP_CHECK="sh 3ds/tools/pm_smoke.sh check $c"; PM_STEP_HOST="sh 3ds/tools/pm_smoke.sh host $c"
fi
echo "post_merge $c cold $cold shots $shots audit $due"
if [ "$due" = 1 ]; then
echo "post_merge 1: generator cachecheck (cold audit)"
if [ -n "${PM_STEP_GEN:-}" ]; then sh -c "$PM_STEP_GEN" > /dev/null || exit 1
else PM_CACHE=check PM_KEY_ONLY=1 sh 3ds/build.sh > /dev/null || exit 1; fi
else echo "post_merge 1: audit not due (stamp $sd $sk), no cold generator check"; fi
echo "post_merge 2: basebin prebuild of $c"
if [ -n "${PM_STEP_PREBUILD:-}" ]; then sh -c "$PM_STEP_PREBUILD" || exit 2
else $PY 3ds/tools/bench.py base --prebuild --commit "$c" --row POSTMERGE || exit 2; fi
fl=""; [ "$due" = 1 ] && fl="$fl --cold"; [ "$shots" = 1 ] && fl="$fl --shots"
echo "post_merge 3: basebin cachecheck$fl"
if [ -n "${PM_STEP_CHECK:-}" ]; then sh -c "$PM_STEP_CHECK" || exit 3
else $PY 3ds/tools/bench.py base --check --commit "$c"$fl --row POSTMERGE || exit 3; fi
if [ "$due" = 1 ] && [ "$smoke" = 0 ]; then mkdir -p "$AUD"; printf '%s %s\n' "$today" "$cid" > "$STAMP.tmp" && mv -f "$STAMP.tmp" "$STAMP"; echo "post_merge audit passed, stamp $today"; fi
# HOSTSEL: the full host test set (no unit skipped). A unit with a stored pass that fails now is a stale entry: exit 4.
hs=on; [ "$due" = 1 ] && hs=all # AUDIT tier: every unit only when the audit is due (day or cache input id); else the affected units
echo "post_merge 4: host test (PM_HOSTSEL=$hs)"
if [ -n "${PM_STEP_HOST:-}" ]; then sh -c "$PM_STEP_HOST" > build3ds/out/post_merge_host.txt 2>&1 || { tail -n 20 build3ds/out/post_merge_host.txt; exit 4; }
else PM_HOSTSEL=$hs sh 3ds/tools/nd_host_test.sh > build3ds/out/post_merge_host.txt 2>&1 || { tail -n 20 build3ds/out/post_merge_host.txt; exit 4; }; fi
echo "post_merge ok"
