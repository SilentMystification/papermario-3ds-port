# FIXTOOLS (BUILDCACHE): the fixture helper copies every tracked tool, so a new script that a tool calls does not break a fixture.
# A temp tree with a caller script (fx_caller.sh, the wt_new.sh pattern: it calls a helper) and the helper (fx_helper.sh, new):
#  1. the helper style (fx_copy_tools) copies both and the caller runs: PASS
#  2. the seeded old style (a list of scripts that misses the new helper) makes the caller fail: the unit must catch it
#  3. the real pipetest fixture (pt_main) copies the real tools (wt_new.sh and game_local.sh among them)
# Prints one line per check; exit 1 on a failure.
ROOT=$(pwd)
. "$ROOT/3ds/tests/lib/fixture_tools.sh"
T=$(mktemp -d "${TMPDIR:-/tmp}/fixtools.XXXXXX") || { echo "fixtools FAIL mktemp"; exit 1; }
fail=0
S="$T/src"
mkdir -p "$S/3ds/tools" && git -C "$S" init -q -b main && git -C "$S" config user.email t@t && git -C "$S" config user.name t || { echo "fixtools FAIL: source repo"; exit 1; }
printf '#!/bin/sh\nsh "$(dirname "$0")/fx_helper.sh"\n' > "$S/3ds/tools/fx_caller.sh"
printf '#!/bin/sh\necho helper-ok\n' > "$S/3ds/tools/fx_helper.sh"
git -C "$S" add -A && git -C "$S" commit -q -m "tools" || { echo "fixtools FAIL: commit"; exit 1; }

# 1. helper style
N="$T/new"
if fx_copy_tools "$S" "$N" && [ "$(sh "$N/3ds/tools/fx_caller.sh" 2>/dev/null)" = helper-ok ]; then
    echo "fixtools PASS helper style copies the new helper and the caller runs"
else echo "fixtools FAIL helper style"; fail=1; fi

# 2. seeded old style: the list of the old fixtures (the caller only) misses the new helper: the caller must fail here
O="$T/old"; mkdir -p "$O/3ds/tools"; cp "$S/3ds/tools/fx_caller.sh" "$O/3ds/tools/"
if [ "$(sh "$O/3ds/tools/fx_caller.sh" 2>/dev/null)" = helper-ok ]; then
    echo "fixtools FAIL seeded list style was not caught (the caller ran without its helper)"; fail=1
else echo "fixtools PASS seeded list style caught (the caller fails without its helper)"; fi

# 3. the real pipetest fixture copies the real tools (wt_new.sh calls game_local.sh)
. "$ROOT/3ds/tests/pipetest/fixture.sh" || { echo "fixtools FAIL: pipetest fixture"; exit 1; }
K=$(pt_kit_repo "$pt_T/kit" k1) && M="$pt_T/main" && pt_main "$M" "$pt_T/kit" > /dev/null && [ -f "$M/3ds/tools/wt_new.sh" ] && [ -f "$M/3ds/tools/game_local.sh" ] \
    && [ "$(find "$M/3ds/tools" -type f | wc -l)" -ge "$(git -C "$ROOT" ls-files 3ds/tools | wc -l)" ] \
    && echo "fixtools PASS pipetest fixture copies every tracked tool" || { echo "fixtools FAIL pipetest fixture copy"; fail=1; }

rm -rf "$T"
[ "$fail" = 0 ] && echo "fixtools: PASS" || echo "fixtools: FAIL"
exit $fail
