#!/bin/sh
# PIPETEST fixture (shared by the pipeline host tests): temp git repos with a kit submodule at libs/ctr-devkit.
# Source it from a host test:  . 3ds/tests/pipetest/fixture.sh   (cwd = the repo root; the tools are read from it)
# pt_root: the repo root. pt_T: a temp folder (removed by the test). Every helper prints its own failure and returns 1.
pt_root=$(pwd)
pt_T=$(mktemp -d) || exit 2
trap 'rm -rf "$pt_T"' EXIT
pt_git() { git -c user.name=pipetest -c user.email=pipetest@localhost -c protocol.file.allow=always -c advice.detachedHead=false "$@"; }

# pt_kit_repo <dir> <text>: a kit repo (its own origin) with one commit; prints its HEAD.
pt_kit_repo() {
    mkdir -p "$1" && pt_git -C "$1" init -q -b main || return 1
    printf '%s\n' "$2" > "$1/kit.txt" && pt_git -C "$1" add kit.txt && pt_git -C "$1" commit -q -m "kit $2" || return 1
    pt_git -C "$1" rev-parse HEAD
}

# pt_main <dir> <kitsrc>: a main repo with the kit as submodule libs/ctr-devkit (gitlink commit = kitsrc HEAD), the
# tools the tests run copied into 3ds/tools, a wt_sync stub (merge_row step 1). Prints the main HEAD.
pt_main() {
    mkdir -p "$1" && pt_git -C "$1" init -q -b main || return 1
    mkdir -p "$1/3ds/tools" "$1/3ds/logs/perf" "$1/docs/handoff" || return 1
    for t in wt_new.sh game_local.sh postmerge_bg.sh merge_row.sh post_merge.sh pm_smoke.sh pipe_doctor.sh; do cp "$pt_root/3ds/tools/$t" "$1/3ds/tools/$t" || return 1; done
    printf '#!/bin/sh\nexit 0\n' > "$1/3ds/tools/wt_sync.sh"
    printf 'x\n' > "$1/README.txt"
    printf 'build3ds/\n' > "$1/.gitignore"
    pt_git -C "$1" add -A && pt_git -C "$1" commit -q -m "main base" || return 1
    pt_git -C "$1" -c protocol.file.allow=always submodule add -q "$2" libs/ctr-devkit || return 1
    pt_git -C "$1" commit -q -m "kit gitlink" || return 1
    pt_git -C "$1" rev-parse HEAD
}

# pt_kit_commit <main> <text>: a new kit commit made INSIDE the main folder's kit (its module store), and the gitlink
# commit on main that sets it. Prints the new kit HEAD.
pt_kit_commit() {
    printf '%s\n' "$2" > "$1/libs/ctr-devkit/kit.txt" || return 1
    pt_git -C "$1/libs/ctr-devkit" add kit.txt && pt_git -C "$1/libs/ctr-devkit" commit -q -m "kit $2" || return 1
    k=$(pt_git -C "$1/libs/ctr-devkit" rev-parse HEAD) || return 1
    pt_git -C "$1" add libs/ctr-devkit && pt_git -C "$1" commit -q -m "gitlink $2" || return 1
    echo "$k"
}

# pt_gitlink <repo> [<commit>]: the kit commit the gitlink of <commit> (default HEAD) names.
pt_gitlink() { pt_git -C "$1" ls-tree "${2:-HEAD}" libs/ctr-devkit | awk '{print $3}'; }

# pt_kit_head <dir>: HEAD of the kit checkout under <dir> (empty when the folder is not a checkout).
pt_kit_head() { [ -e "$1/libs/ctr-devkit/.git" ] && pt_git -C "$1/libs/ctr-devkit" rev-parse HEAD 2>/dev/null; true; }

# pt_check <name> <cond-rc>: prints "PASS name" or "FAIL name", counts in pt_pass / pt_fail.
pt_pass=0; pt_fail=0
pt_check() { if [ "$2" = 0 ]; then pt_pass=$((pt_pass + 1)); echo "PASS $1"; else pt_fail=$((pt_fail + 1)); echo "FAIL $1"; fi; }
