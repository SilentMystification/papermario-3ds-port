#!/bin/sh
# KITKEY: build_key.in_manifest of a submodule path in a scratch build (GIT_DIR = the superproject store, as scratch_build sets it).
# The kit commit (the gitlink) is only in <common git dir>/modules/<name>. The key must list the kit blob ids from there.
# Host shell test (not in nd_host: the host image has no git). Run: sh 3ds/tests/kitkey/run.sh. Prints "kitkey ok", exit 1 on a failure.
R=$(pwd); T=$(mktemp -d) || exit 1
fail() { echo "kitkey FAIL: $1"; rm -rf "$T"; exit 1; }
# the kit repo and the superproject with the kit as submodule
git init -q "$T/kit" && printf 'int a;\n' > "$T/kit/r.c" && git -C "$T/kit" add r.c && git -C "$T/kit" -c user.name=t -c user.email=t@t commit -qm k1
git init -q "$T/main" && git -C "$T/main" -c protocol.file.allow=always submodule add -q "$T/kit" libs/ctr-devkit >/dev/null 2>&1 || fail "submodule add"
git -C "$T/main" -c user.name=t -c user.email=t@t commit -qm m1
REVC=$(git -C "$T/main" rev-parse HEAD); KITC=$(git -C "$T/main" ls-tree HEAD -- libs/ctr-devkit | cut -f1 | cut -d' ' -f3)
[ -n "$KITC" ] || fail "no gitlink"
# the scratch build: the kit files without .git, the superproject .gitmodules, GIT_DIR set to the superproject store
S=$T/scratch; mkdir -p "$S/libs/ctr-devkit" && cp "$T/main/.gitmodules" "$S/" && cp "$T/kit/r.c" "$S/libs/ctr-devkit/"
[ -e "$T/main/.git/modules/libs/ctr-devkit" ] || fail "no module store"
BLOB=$(git -C "$T/kit" hash-object r.c)
cd "$S" || fail "cd"
out=$(GIT_DIR="$T/main/.git" PM_BUILD_REV="$REVC" MAIN_ROOT="$T" OUT="$T/out" PYTHONDONTWRITEBYTECODE=1 python3 -I -c "
import sys; sys.path.insert(0, '$R/3ds/tools'); import build_key as b
for ln in b.in_manifest(['libs/ctr-devkit']): print(ln)" 2>&1) || fail "in_manifest: $out"
cd "$R" || exit 1
echo "$out" | grep -q "^libs/ctr-devkit/r.c.b:$BLOB\$" || fail "kit blob id missing: $out"
rm -rf "$T"
echo "kitkey ok (gitlink commit read from the submodule store under GIT_DIR)"
