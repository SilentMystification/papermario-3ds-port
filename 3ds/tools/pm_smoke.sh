#!/bin/sh
# PIPETEST: the stub of one post_merge.sh step for --smoke: sh 3ds/tools/pm_smoke.sh <gen|prebuild|check|host> <commit>.
# Prints one line (and appends it to build3ds/out/pm_steps.log, the proof that the step ran) "pm_smoke <step> <commit>" and exits 0. PM_SMOKE_FAIL=<step>: that step exits 1 (a seeded fault).
step=${1:?usage: sh 3ds/tools/pm_smoke.sh <gen|prebuild|check|host> <commit>}
echo "pm_smoke $step ${2:-}"
echo "pm_smoke $step ${2:-}" >> build3ds/out/pm_steps.log 2>/dev/null
[ "${PM_SMOKE_FAIL:-}" = "$step" ] && { echo "pm_smoke: seeded fault in $step" >&2; exit 1; }
exit 0
