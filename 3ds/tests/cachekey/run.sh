#!/bin/sh
# PIPE11 cache key test: two worktrees of the same commit give one artifact key (the merge gate builds in a throwaway
# worktree; push-build on the main folder must hit the stored artifact). Steps: this worktree builds with no lane (stores
# the artifact when missing); a throwaway worktree of HEAD (submodule initialised) builds with no lane and must print
# "build: cached". Prints "cachekey: PASS" or "cachekey: FAIL <why>"; exit 1 on FAIL. Needs the docker build image (a cold
# first build takes about 100 s). Run from the repo root: sh 3ds/tests/cachekey/run.sh
ROOT=$(git rev-parse --show-toplevel 2>/dev/null) || ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
cd "$ROOT" || exit 2
T=$(mktemp -d) || exit 2
D="$ROOT/build3ds/out/cachekey"; mkdir -p "$D"
W="$T/gate"
cleanup() { git worktree remove --force "$W" >/dev/null 2>&1; rm -rf "$T"; }
trap cleanup EXIT
# the build key file goes: an up-to-date tree skips without the artifact store, so the first build must take the store path
rm -f "$ROOT/build3ds/build_key.txt"
env -u PM_LANE -u PM_ROW sh 3ds/build.sh > "$D/first.txt" 2>&1 || { echo "cachekey: FAIL first build exit $?: see $D/first.txt"; exit 1; }
git worktree add --detach "$W" HEAD >/dev/null 2>&1 || { echo "cachekey: FAIL worktree add"; exit 1; }
(cd "$W" && git -c protocol.file.allow=always submodule update --init libs/ctr-devkit >/dev/null 2>&1) || { echo "cachekey: FAIL submodule init"; exit 1; }
(cd "$W" && env -u PM_LANE -u PM_ROW sh 3ds/build.sh > "$D/second.txt" 2>&1) || { echo "cachekey: FAIL second build exit $?: see $T/second.txt"; exit 1; }
if grep -q "^build: cached " "$D/second.txt"; then echo "cachekey: PASS (two worktrees of one commit: one artifact key)"; exit 0; fi
echo "cachekey: FAIL the second worktree did not hit the artifact: $(grep '^build:' "$D/second.txt" | head -1)"
exit 1
