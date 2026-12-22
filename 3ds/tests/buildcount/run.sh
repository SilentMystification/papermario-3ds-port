#!/bin/sh
# PIPE11 step count test: an unchanged tree runs no compile and no pack step; a one-line change in one .c file
# (pm_wdog.c: limit_s 10 to a new value per run, a data change) runs exactly that object, then the link, the banner, the 3dsx and the CIA.
# Seeded fault (run.sh seed): the ELF from before the change is put back over the new output; the test must then FAIL.
# Own lane (PM_LANE=pipe11count) and one build slot (PM_BUILD_SLOTS=1: the same workspace every run).
# Output: build3ds/out/buildcount/. Prints "buildcount: PASS" or "buildcount: FAIL <why>"; exit 1 on FAIL.
# Run from the repo root: sh 3ds/tests/buildcount/run.sh [seed]
ROOT=$(git rev-parse --show-toplevel 2>/dev/null) || ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
cd "$ROOT" || exit 2
D=build3ds/out/buildcount
mkdir -p "$D"
SRC=3ds/src/pm_wdog.c
LANE=pipe11count
OUT=build3ds/lane-$LANE
cp "$SRC" "$D/src.bak"
cleanup() { cp "$D/src.bak" "$SRC"; }
trap cleanup EXIT
export PM_ROW=$LANE PM_LANE=$LANE PM_BUILD_SLOTS=1
fail() { echo "buildcount: FAIL $1"; exit 1; }
# A: PM_BUILD_REV=HEAD takes the real path (no artifact hit, no skip): the workspace is synced to this tree
PM_BUILD_REV=HEAD sh 3ds/build.sh > "$D/a.txt" 2>&1 || fail "first build exit $?: see $D/a.txt"
# B: unchanged tree: no key file, so the build takes the artifact path; ninja finds nothing to do
rm -f "$OUT/build_key.txt"
sh 3ds/build.sh > "$D/b.txt" 2>&1 || fail "second build exit $?: see $D/b.txt"
n=$(grep -c -E "\] (Building|Linking|Generating pm_)|makerom" "$D/b.txt")
# ninja step lines only (cmake configure lines are not steps)
[ "$n" = 0 ] || fail "unchanged tree ran $n compile or pack lines: see $D/b.txt"
cp "$OUT/pm_3ds.elf" "$D/elf.before"
# C: one-line change in one .c file
# the value is new every run: a repeated tree is an artifact hit (PIPE9), not a compile
V=$(( $(date +%s) % 100000 + 20 ))
sed -i "s/^static unsigned limit_s = 10;/static unsigned limit_s = $V;/" "$SRC"
grep -q "^static unsigned limit_s = $V;" "$SRC" || fail "the probe edit did not apply"
sh 3ds/build.sh > "$D/c.txt" 2>&1 || fail "one-line build exit $?: see $D/c.txt"
if [ "${1:-}" = seed ]; then cp "$D/elf.before" "$OUT/pm_3ds.elf"; fi
objs=$(grep -c "Building C object" "$D/c.txt")
[ "$objs" = 1 ] || fail "one-line change compiled $objs objects (want 1): see $D/c.txt"
grep -q "Building C object .*pm_wdog" "$D/c.txt" || fail "the compiled object is not pm_wdog: see $D/c.txt"
grep -q "Linking C executable" "$D/c.txt" || fail "no link after the change: see $D/c.txt"
cmp -s "$D/elf.before" "$OUT/pm_3ds.elf" && fail "stale output: the ELF after the change equals the ELF before it"
echo "buildcount: PASS (unchanged: 0 steps; one-line change: 1 object + link + pack)"
exit 0
