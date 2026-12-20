#!/bin/sh
# PIPETEST: pipe_doctor.sh on a fixture main folder (3ds/tests/pipetest/fixture.sh). The valid fixture prints DOCTOR OK; each
# seeded invariant violation prints its DOCTOR FAIL line (kit, store, hostkey, disk, fail). Run from the repo root (host shell).
# Prints "doctor: N PASS, M FAIL"; exit 1 on any FAIL.
. 3ds/tests/pipetest/fixture.sh
DR="$pt_root/3ds/tools/pipe_doctor.sh"
K1=$(pt_kit_repo "$pt_T/kitsrc" kit1) || exit 1
M="$pt_T/main"
pt_main "$M" "$pt_T/kitsrc" >/dev/null || exit 1
pt_kit_commit "$M" kit2 >/dev/null || exit 1
mkdir -p "$M/build3ds/out" && cp "$DR" "$M/3ds/tools/pipe_doctor.sh" || exit 1
# a fresh run: the doctor is run with the disk seam over 20 GB
run_dr() { (cd "$M" && PIPE_DOCTOR_FREE_KB=99999999 sh 3ds/tools/pipe_doctor.sh 2>&1); }

out=$(run_dr); r=$?
[ "$r" = 0 ] && printf '%s\n' "$out" | grep -q "^DOCTOR OK$"; pt_check "doctor: valid tree is OK" $?

# kit: the checkout is an older kit commit than the gitlink
pt_git -C "$M/libs/ctr-devkit" checkout -q "$K1"
out=$(run_dr); r=$?
[ "$r" = 1 ] && printf '%s\n' "$out" | grep -q "^DOCTOR FAIL kit of"; pt_check "doctor: seeded kit mismatch fails" $?
pt_git -C "$M/libs/ctr-devkit" checkout -q "$(pt_gitlink "$M")"

# store: the gitlink names a commit the kit module store does not have
pt_git -C "$M" update-index --cacheinfo 160000,0123456789012345678901234567890123456789,libs/ctr-devkit
pt_git -C "$M" commit -q -m "seeded: gitlink in no store" || exit 1
out=$(run_dr); r=$?
printf '%s\n' "$out" | grep -q "^DOCTOR FAIL kit commit .* not in the kit module store"; pt_check "doctor: seeded missing kit commit fails" $?
[ "$r" = 1 ]; pt_check "doctor: missing kit commit gives rc 1" $?
pt_git -C "$M" reset -q --hard HEAD~1

# hostkey: a folder older than 30 min with no busy marker; a young busy one is kept
mkdir -p "$M/build3ds/out/hostkey_old" && touch -d "2 hours ago" "$M/build3ds/out/hostkey_old"
out=$(run_dr)
printf '%s\n' "$out" | grep -q "^DOCTOR FAIL stale hostkey folder build3ds/out/hostkey_old/"; pt_check "doctor: seeded stale hostkey folder fails" $?
rm -rf "$M/build3ds/out/hostkey_old"
mkdir -p "$M/build3ds/out/hostkey_busy" && touch -d "2 hours ago" "$M/build3ds/out/hostkey_busy" && : > "$M/build3ds/out/hostkey_busy/busy"
out=$(run_dr); r=$?
[ "$r" = 0 ]; pt_check "doctor: busy hostkey folder is kept" $?
rm -rf "$M/build3ds/out/hostkey_busy"

# disk: free space under 20 GB (the seam PIPE_DOCTOR_FREE_KB, then the fake df: the path and mount it measured are printed)
out=$(cd "$M" && PIPE_DOCTOR_FREE_KB=1000 sh 3ds/tools/pipe_doctor.sh 2>&1); r=$?
[ "$r" = 1 ] && printf '%s\n' "$out" | grep -q "^DOCTOR FAIL free disk"; pt_check "doctor: seeded low disk fails" $?
cat > "$pt_T/fakedf" <<'FAKE'
#!/bin/sh
echo 'Filesystem 1024-blocks Used Available Capacity Mounted on'
echo 'fake 100 90 1000 90% /fake/mount'
FAKE
out=$(cd "$M" && PIPE_DOCTOR_DF="sh $pt_T/fakedf" sh 3ds/tools/pipe_doctor.sh 2>&1); r=$?
[ "$r" = 1 ] && printf '%s\n' "$out" | grep -q "^DOCTOR FAIL free disk .*(mount /fake/mount)"; pt_check "doctor: fake df (1000 KB free on /fake/mount) fails, names the mount" $?
cat > "$pt_T/fakedf2" <<'FAKE'
#!/bin/sh
echo 'Filesystem 1024-blocks Used Available Capacity Mounted on'
echo 'fake 100 10 99999999 10% /big/mount'
FAKE
out=$(cd "$M" && PIPE_DOCTOR_DF="sh $pt_T/fakedf2" sh 3ds/tools/pipe_doctor.sh 2>&1); r=$?
[ "$r" = 0 ] && printf '%s\n' "$out" | grep -q "^doctor disk: .* on /big/mount"; pt_check "doctor: fake df with room is OK and prints the measured mount" $?

# --fix: a stale hostkey folder is removed; a busy one is kept
mkdir -p "$M/build3ds/out/hostkey_fix" && touch -d "2 hours ago" "$M/build3ds/out/hostkey_fix"
(cd "$M" && PIPE_DOCTOR_FREE_KB=99999999 sh 3ds/tools/pipe_doctor.sh --fix > "$pt_T/fixout" 2>&1); r=$?
[ "$r" = 0 ] && [ ! -d "$M/build3ds/out/hostkey_fix" ] && grep -q "^DOCTOR FIXED stale hostkey folder build3ds/out/hostkey_fix/" "$pt_T/fixout"; pt_check "doctor: --fix removes a stale hostkey folder and rc 0" $?

# fail: a FAIL file of an older commit that HEAD fixes (HEAD passed) is a leftover; a FAIL file of HEAD itself is not
H=$(pt_git -C "$M" rev-parse HEAD); sH=$(pt_git -C "$M" rev-parse --short HEAD); P=$(pt_git -C "$M" rev-parse HEAD~1)
printf 'commit %s\nstep 21\noutput x\ntime now\n' "$P" > "$M/build3ds/out/postmerge_FAIL.txt"
printf 'post_merge %s rc 0 cold 1 shots 1\n' "$H" > "$M/build3ds/out/post_merge_$sH.done"
out=$(run_dr); r=$?
printf '%s\n' "$out" | grep -q "^DOCTOR FAIL leftover"; pt_check "doctor: seeded leftover FAIL file fails" $?
printf 'commit %s\nstep 21\noutput x\ntime now\n' "$H" > "$M/build3ds/out/postmerge_FAIL.txt"
out=$(run_dr); r=$?
[ "$r" = 0 ]; pt_check "doctor: FAIL file of HEAD itself is not a leftover" $?

echo "doctor: $pt_pass PASS, $pt_fail FAIL"
[ "$pt_fail" -eq 0 ] || exit 1
exit 0
