# FIXTOOLS (BUILDCACHE): the shared fixture helper of the test fixtures. Source it; do not run it.
# fx_copy_tools <repo> <dest>: copies every TRACKED file of 3ds/tools of <repo> into <dest>/3ds/tools (same relative path,
# subfolders made). No list of scripts is kept anywhere: a tool that another tool calls (wt_new.sh calls game_local.sh) is
# copied with the rest, so a new script never breaks a fixture at a distance. Returns 1 when a copy fails (the failure is printed).
# PIPE6: one cp for the whole list (xargs), not one mkdir and one cp per file (6.6 s per call of 868 files, FACT; now 0.08 s).
fx_copy_tools() {
    mkdir -p "$2/3ds/tools" || { echo "fixture: cannot make $2/3ds/tools" >&2; return 1; }
    dst=$(cd "$2" && pwd) || return 1
    git -C "$1" ls-files -z 3ds/tools | (cd "$1" && xargs -0 -r cp --parents -t "$dst") \
        || { echo "fixture: copy of 3ds/tools from $1 failed" >&2; return 1; }
}
