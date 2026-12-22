#!/bin/sh
# PIPE13: the stub ndlogs.c that host_prep.sh writes must define pm_log_w weak. A unit (nd_r11_test.c and others) defines its own
# pm_log_w and links with the stub: a strong stub gives "multiple definition of pm_log_w". Seed: the weak attribute is cut out;
# the link of a unit's pm_log_w with that stub must then fail. Run from the repo root.
set -u
D=build3ds/out/ndlogs_weak; rm -rf "$D"; mkdir -p "$D" || { echo "ndlogs FAIL mkdir"; exit 1; }
line=$(grep '^  printf "void pm_log_d' 3ds/tools/host_prep.sh) || { echo "ndlogs FAIL: no ndlogs printf line in host_prep.sh"; exit 1; }
body=${line#*printf \"}; body=${body%%\" > /tmp/ndlogs.c*}
printf "$body" > "$D/ndlogs.c"
printf 'void pm_log_w(const char* f, ...) { (void)f; }\nint main(void) { return 0; }\n' > "$D/unit.c"
fail=0
if ! grep -q '__attribute__((weak)) void pm_log_w' "$D/ndlogs.c"; then echo "ndlogs FAIL: the stub pm_log_w is not weak"; fail=1; fi
if gcc -m32 -w -o "$D/t_ok" "$D/unit.c" "$D/ndlogs.c" 2>/dev/null || gcc -w -o "$D/t_ok" "$D/unit.c" "$D/ndlogs.c"; then
    echo "ndlogs PASS a unit's own pm_log_w links with the stub"
else echo "ndlogs FAIL: a unit's pm_log_w and the stub do not link"; fail=1; fi
sed 's/__attribute__((weak)) //' "$D/ndlogs.c" > "$D/ndlogs_seed.c"
if gcc -w -o "$D/t_seed" "$D/unit.c" "$D/ndlogs_seed.c" 2>/dev/null; then
    echo "ndlogs FAIL: the seeded strong stub was not caught"; fail=1
else echo "ndlogs seed ok: the strong stub fails to link (caught)"; fi
[ "$fail" = 0 ] && echo "ndlogs: PASS" || echo "ndlogs: FAIL"
exit $fail
