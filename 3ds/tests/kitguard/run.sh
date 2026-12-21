#!/bin/sh
# KIT host test (PIPE4 C): a gitlink a row sets must be a commit on the kit main; a row never carries its own kit commit.
# Five cases in temp git repos with a local submodule libs/ctr-devkit. Run from the repo root:
#   sh 3ds/tests/kitguard/run.sh
# Cases: (a) the kit commit lands on the kit main first, the row moves the gitlink: merged, main's kit at the gitlink;
# (b) an unreachable submodule commit: merge_row refuses (exit 9), main unchanged;
# (c) a kit commit in the store that is not on the kit main: merge_row refuses (exit 9, one message), main unchanged;
# (d) wt_new.sh with a gitlink missing in main: exit 0, submodule at main's base commit (WARN line);
# (e) wt_new.sh with a present gitlink: exit 0, submodule at the gitlink.
# MERGE_ROW overrides the merge_row.sh path (seeded fault: a copy without the kit-main check must fail case (c)).
# Prints "kitguard: N/5 PASS"; exit 0 only when all pass.
set -u
ROOT=$(git rev-parse --show-toplevel) || exit 2
# the merge gate is stubbed in this fixture (its merges run the stubs, not the real build and tests)
export PM_FG_BUILD="true" PM_FG_C0="echo c0gate calls 0 interp 0 state 0" PM_FG_HOST="true" PM_FG_TESTS="true"
SCRIPT="${MERGE_ROW:-$ROOT/3ds/tools/merge_row.sh}"
WTNEW="$ROOT/3ds/tools/wt_new.sh"
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
MSG="$T/msg.txt"; echo "merge X" > "$MSG"
OUT="$T/out.txt"
FAKE=0123456789012345678901234567890123456789

cat > "$T/wt_gc_stub.sh" <<'STUB'
#!/bin/sh
# stub for wt_gc.sh --apply --only <row>: removes the row worktree only
row=$3
if [ -d "build3ds/wt/$row" ]; then git worktree remove --force "build3ds/wt/$row"; fi
exit 0
STUB
export WT_GC="$T/wt_gc_stub.sh"

# mkrepo <dir>: main repo with libs/ctr-devkit as a submodule of $T/subsrc (kit main commit S0, the gitlink)
mkrepo() {
    if [ ! -d "$T/subsrc" ]; then
        mkdir -p "$T/subsrc" && cd "$T/subsrc" || exit 2
        git init -q -b main && git config core.autocrlf false
        echo s0 > s0.txt && git add s0.txt && git -c user.email=t@t -c user.name=t commit -q -m "sub s0"
    fi
    d="$T/$1"; mkdir -p "$d"; cd "$d" || exit 2
    git init -q -b main && git config user.email t@t && git config user.name t && git config core.autocrlf false
    git config protocol.file.allow always
    mkdir -p docs/handoff 3ds/logs/perf 3ds/tools
    . "$ROOT/3ds/tests/lib/fixture_tools.sh" && fx_copy_tools "$ROOT" "$d" || exit 2 # FIXTOOLS: every tracked tool; the stubs below replace one
    echo "row X" > docs/handoff/row_X.md
    printf '#!/bin/sh\nexit 0\n' > 3ds/tools/game_local.sh
    printf 'build3ds/\n' > .gitignore
    echo base > f.txt
    git add -A && git commit -q -m base
    git -c protocol.file.allow=always submodule add -q "$T/subsrc" libs/ctr-devkit
    git commit -q -m "add sub"
}
sha_of() { git -C "$1" rev-parse HEAD; }
pass=0; n=0
result() {
    n=$((n+1))
    if [ "$1" = yes ]; then pass=$((pass+1)); echo "  PASS $2"; else echo "  FAIL $2"; sed 's/^/      /' "$OUT"; fi
}

# (a) the kit commit S1 lands on the kit main; the row only moves the gitlink to it: merged, main's kit at S1
mkrepo a
S0=$(sha_of libs/ctr-devkit)
( cd libs/ctr-devkit && echo s1 > s1.txt && git add s1.txt && git -c user.email=t@t -c user.name=t commit -q -m "kit s1" )
S1=$(sha_of libs/ctr-devkit)
git -C libs/ctr-devkit checkout -q --detach "$S0"
git worktree add -q build3ds/wt/X -b X main
( cd build3ds/wt/X && git update-index --cacheinfo "160000,$S1,libs/ctr-devkit" && git -c user.email=t@t -c user.name=t commit -q -m "X: kit s1" )
git checkout -q main && echo m > main.txt && git add main.txt && git commit -q -m "main: m"
sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc" = 0 ] && [ "$(sha_of libs/ctr-devkit)" = "$S1" ] && [ -z "$(git rev-parse --verify -q refs/heads/X)" ] && [ ! -d build3ds/wt/X ]; then p=yes; fi
result $p "(a) kit commit on the kit main, row moves the gitlink: merged, main kit at it rc=$rc"

# (b) row sets a submodule commit that exists nowhere: exit 9, main unchanged, branch kept
mkrepo b
git worktree add -q build3ds/wt/X -b X main
( cd build3ds/wt/X && git update-index --cacheinfo "160000,$FAKE,libs/ctr-devkit" && git -c user.email=t@t -c user.name=t commit -q -m "X: fake sub" )
git checkout -q main && echo m > main.txt && git add main.txt && git commit -q -m "main: m"
before=$(git rev-parse HEAD)
sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc" = 9 ] && [ "$(git rev-parse HEAD)" = "$before" ] && [ -n "$(git rev-parse --verify -q refs/heads/X)" ]; then p=yes; fi
result $p "(b) unreachable submodule commit: refused exit 9 rc=$rc"

# (c) a kit commit that is in the store but not on the kit main (detached): exit 9 with the kit-main message, main unchanged
mkrepo c
S0=$(sha_of libs/ctr-devkit)
( cd libs/ctr-devkit && git checkout -q --detach && echo s2 > s2.txt && git add s2.txt && git -c user.email=t@t -c user.name=t commit -q -m "kit s2 off main" )
S2=$(sha_of libs/ctr-devkit)
git -C libs/ctr-devkit checkout -q --detach "$S0"
git worktree add -q build3ds/wt/X -b X main
( cd build3ds/wt/X && git update-index --cacheinfo "160000,$S2,libs/ctr-devkit" && git -c user.email=t@t -c user.name=t commit -q -m "X: kit s2" )
git checkout -q main && echo m > main.txt && git add main.txt && git commit -q -m "main: m"
before=$(git rev-parse HEAD)
sh "$SCRIPT" X "$MSG" > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc" = 9 ] && [ "$(git rev-parse HEAD)" = "$before" ] && grep -q "not on the kit main" "$OUT"; then p=yes; fi
result $p "(c) kit commit off the kit main: refused exit 9 rc=$rc"

# (d) wt_new.sh: gitlink of main missing in main's store: exit 0, submodule at main's base commit
mkrepo d
S0=$(sha_of libs/ctr-devkit)
git update-index --cacheinfo "160000,$FAKE,libs/ctr-devkit" && git -c user.email=t@t -c user.name=t commit -q -m "fake gitlink"
sh "$WTNEW" W > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc" = 0 ] && [ "$(sha_of build3ds/wt/W/libs/ctr-devkit)" = "$S0" ] && grep -q "WARN submodule libs/ctr-devkit" "$OUT"; then p=yes; fi
result $p "(d) wt_new with missing gitlink: base commit used rc=$rc"

# (e) wt_new.sh: gitlink present in main's store: exit 0, submodule at the gitlink, no WARN line
mkrepo e
S0=$(sha_of libs/ctr-devkit)
sh "$WTNEW" W > "$OUT" 2>&1; rc=$?
p=no
if [ "$rc" = 0 ] && [ "$(sha_of build3ds/wt/W/libs/ctr-devkit)" = "$S0" ] && ! grep -q WARN "$OUT"; then p=yes; fi
result $p "(e) wt_new with present gitlink: rc=$rc"

if [ "$pass" = "$n" ]; then echo "kitguard: $pass/$n PASS"; exit 0; fi
echo "kitguard: $pass/$n PASS"; exit 1
