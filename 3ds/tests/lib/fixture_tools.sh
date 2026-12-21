# FIXTOOLS (BUILDCACHE): the shared fixture helper of the test fixtures. Source it; do not run it.
# fx_copy_tools <repo> <dest>: copies every TRACKED file of 3ds/tools of <repo> into <dest>/3ds/tools (same relative path,
# subfolders made). No list of scripts is kept anywhere: a tool that another tool calls (wt_new.sh calls game_local.sh) is
# copied with the rest, so a new script never breaks a fixture at a distance. Returns 1 when a copy fails (the failure is printed).
fx_copy_tools() {
    mkdir -p "$2/3ds/tools" || { echo "fixture: cannot make $2/3ds/tools" >&2; return 1; }
    git -C "$1" ls-files 3ds/tools | while IFS= read -r f; do
        mkdir -p "$2/$(dirname "$f")" && cp "$1/$f" "$2/$f" || { echo "fixture: copy of $f failed" >&2; exit 1; }
    done
}
