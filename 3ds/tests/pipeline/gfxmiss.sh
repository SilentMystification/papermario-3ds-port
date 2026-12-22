#!/bin/sh
# PIPE13: a gfx-table miss (the gfx input changed) must never reuse a stored unit result, and a failed gen_gfx_tab must fail the run.
# Checked on the text of nd_host_test.sh (the three guards): (1) the hostsel lookup runs only on a gfx hit, (2) the unit container
# runs gen_gfx_tab with an explicit failure line and an output check, (3) the store runs on a miss only after the gfx step passed.
# Each guard has a seed (its text cut out of a copy): the check must then fail. Run from the repo root.
set -u
S=3ds/tools/nd_host_test.sh
D=build3ds/out/gfxmiss; rm -rf "$D"; mkdir -p "$D" || { echo "gfxmiss FAIL mkdir"; exit 1; }
fail=0
guard1() { grep -q 'if \[ "${PM_CACHE:-on}" != off \] && \[ -z "$UNIT" \] && \[ "$GFXMISS" = 0 \]; then \$PY 3ds/tools/hostsel.py lookup' "$1"; }
guard2() { grep -q 'gen_gfx_tab failed: no output >&2; exit 1; }' "$1" && grep -q 'gen_gfx_tab.sh /gcw/nd_gfx_tab.c /gcw || {' "$1"; }
guard3() { grep -q '{ \[ "$GFXMISS" = 0 \] || \[ "$hrc" = 0 \]; }; then \$PY' "$1"; }
for g in 1 2 3; do
    if guard$g "$S"; then echo "gfxmiss PASS guard $g is in nd_host_test.sh"; else echo "gfxmiss FAIL guard $g missing"; fail=1; fi
done
# seeds: each cut-out copy must fail its guard
sed 's/ && \[ "\$GFXMISS" = 0 \]; then \$PY 3ds\/tools\/hostsel.py lookup/; then $PY 3ds\/tools\/hostsel.py lookup/' "$S" > "$D/s1.sh"
sed 's/ || { echo gen_gfx_tab failed: the step exited non-zero >&2; exit 1; }; \[ -s \/gcw\/nd_gfx_tab.c \] || { echo gen_gfx_tab failed: no output >&2; exit 1; };//' "$S" > "$D/s2.sh"
sed 's/ && { \[ "\$GFXMISS" = 0 \] || \[ "\$hrc" = 0 \]; }; then/; then/' "$S" > "$D/s3.sh"
for g in 1 2 3; do
    if guard$g "$D/s$g.sh"; then echo "gfxmiss FAIL seed $g not caught"; fail=1; else echo "gfxmiss seed $g ok: caught"; fi
done
[ "$fail" = 0 ] && echo "gfxmiss: PASS" || echo "gfxmiss: FAIL"
exit $fail
