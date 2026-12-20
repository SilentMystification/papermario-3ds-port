#!/bin/sh
# push_variant_test.sh: host test of push_variant.sh with stub build, package, devlink and push_data (no build, no console).
# Checks: the variant to the package.sh argument and PM_HEADER/PM_NOASSET, lite triggers push_data (with --rom), full does not,
# a failed install stops before the data step. Seeded fault: a copy without the lite branch must fail.
cd "$(dirname "$0")/../.." || exit 2
O=build3ds/out/push_variant_test
rm -rf "$O"; mkdir -p "$O/pkg/full-n3ds/sd/cia" "$O/pkg/lite-o3ds/sd/cia" "$O/pkg/lite-n3ds/sd/cia" "$O/pkg/full-o3ds/sd/cia"
for v in full-n3ds lite-n3ds full-o3ds lite-o3ds; do printf 'cia-%s' "$v" > "$O/pkg/$v/sd/cia/pm_3ds.cia"; done
cat > "$O/stub.sh" <<'STUB'
#!/bin/sh
# records "<tool> <args> env PM_HEADER PM_NOASSET"; package.sh copies the stub CIA into build3ds/out/pkg (test copy below)
echo "$(basename "$1") $* header=$PM_HEADER noasset=$PM_NOASSET" >> "$PV_LOG"
case "$1" in
  push_data.py) echo "push_data: pushed 2, current 1"; exit ${PV_PD_RC:-0} ;;
  devlink.py) [ "$PV_INSTALL_RC" = 0 ] || exit "$PV_INSTALL_RC"; exit 0 ;;
esac
exit 0
STUB
chmod +x "$O/stub.sh"
run() {
  PV_LOG="$O/log.txt" PV_PD_RC=${PV_PD_RC:-0} PV_INSTALL_RC=${PV_INSTALL_RC:-0} PM_ROW=ASSETS10 PM_LANE=ASSETS10 \
  PV_BUILD="$O/stub.sh build.sh" PV_PACKAGE="$O/stub.sh package.sh" PV_DEVLINK="$O/stub.sh devlink.py" PV_PUSHDATA="$O/stub.sh push_data.py" PV_PKG="$O/pkg" \
  sh "${PV:-3ds/tools/push_variant.sh}" "$@"
}
fail() { echo "FAIL push_variant_test: $1"; exit 1; }
rm -f "$O/log.txt"; out=$(run 192.0.2.1 full n3ds) || fail "full n3ds rc"
grep -q "^package.sh package.sh full-n3ds" "$O/log.txt" || fail "full n3ds package args"
grep -q "^build.sh build.sh header=n3ds noasset=0" "$O/log.txt" || fail "full n3ds build env"
grep -q "^push_data" "$O/log.txt" && fail "full pushed data"
echo "$out" | grep -q "^push_variant: full-n3ds cia" || fail "full result line"
rm -f "$O/log.txt"; out=$(run 192.0.2.1 lite) || fail "lite n3ds rc"
grep -q "^package.sh package.sh lite-n3ds" "$O/log.txt" || fail "lite package args"
grep -q "^build.sh build.sh header=n3ds noasset=1" "$O/log.txt" || fail "lite build env"
grep -q "^push_data.py push_data.py 192.0.2.1 --rom ver/us/baserom.z64" "$O/log.txt" || fail "lite did not push data"
echo "$out" | grep -q "items pushed 2" || fail "lite result line: $out"
rm -f "$O/log.txt"; run 192.0.2.1 lite o3ds > /dev/null || fail "lite o3ds rc"
grep -q "^package.sh package.sh lite-o3ds" "$O/log.txt" || fail "lite o3ds args"
grep -q "^build.sh build.sh header=o3ds noasset=1" "$O/log.txt" || fail "lite o3ds build env"
rm -f "$O/log.txt"; PV_INSTALL_RC=1 run 192.0.2.1 lite > /dev/null 2>&1 && fail "failed install passed"
grep -q "push_data" "$O/log.txt" && fail "data step ran after a failed install"
echo "push_variant_test ok (variant args, lite data step, full none, failed install stops)"
# seeded fault: no data step for lite
sed 's/if \[ "\$LV" = lite \]; then/if false; then/' 3ds/tools/push_variant.sh > "$O/push_variant_fault.sh"
if PV="$O/push_variant_fault.sh" run 192.0.2.1 lite > /dev/null 2>&1; then echo "FAIL push_variant_test: seeded fault passed"; exit 1; fi
echo "push_variant_test ok (seeded fault fails)"
