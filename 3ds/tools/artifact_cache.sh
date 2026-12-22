#!/bin/sh
# artifact_cache.sh: the build artifact store keyed by content (PIPE9). Sourced by 3ds/build.sh and by the test
# 3ds/tests/artcache/run.sh. Stores are in <main root>/build3ds/artifacts/<key>/ (git-ignored, shared by all worktrees):
#   done (marker, written last), files (the stored file names), and the files.
# key = sha1 of: "pm-artifact v1", the git tree of the built commit, and the key text (build.sh: the build key, the build
# number with its lane suffix, the commit id, the flags that change the output, the disc art ids). Equal key = equal output.
# A changed source file changes the tree or the build key, so a changed tree never hits.
# Functions:
#   ac_key <tree> <keytext>             prints the key
#   ac_lookup <root> <key> <dest>       copies the stored files to <dest>; exit 0 on a hit, 1 on a miss
#   ac_store <root> <key> <src> <file>... copies the files that exist in <src> (one folder, written last); keeps the newest 8 keys
# AC_KEEP sets the number of kept keys (default 8).

ac_key() { printf 'pm-artifact v1\ntree %s\n%s\n' "$1" "$2" | sha1sum | cut -c1-40; }

ac_lookup() { # <root> <key> <dest>
    acd="$1/build3ds/artifacts/$2"
    [ -f "$acd/done" ] || return 1
    while IFS= read -r acf; do
        [ -n "$acf" ] || continue
        cp -f "$acd/$acf" "$3/$acf" || return 1
    done < "$acd/files"
    touch "$acd" # a hit makes the key the newest (ac_store prunes by the folder time)
    return 0
}

ac_store() { # <root> <key> <src> <file>...
    acr=$1; ack=$2; acs=$3; shift 3
    acb="$acr/build3ds/artifacts"; mkdir -p "$acb"
    act="$acb/.tmp.$ack.$$"; rm -rf "$act"; mkdir -p "$act" || return 1
    : > "$act/files"
    for acf in "$@"; do
        [ -f "$acs/$acf" ] || continue
        cp -f "$acs/$acf" "$act/$acf" || { rm -rf "$act"; return 1; }
        printf '%s\n' "$acf" >> "$act/files"
    done
    [ -f "$act/pm_3ds.3dsx" ] || { rm -rf "$act"; return 1; } # the 3dsx is the one file every hit needs
    : > "$act/done"
    rm -rf "$acb/$ack"; mv -T "$act" "$acb/$ack" 2>/dev/null || { rm -rf "$act"; return 0; }
    # keep the newest AC_KEEP keys (by the time of their last store or hit)
    find "$acb" -mindepth 1 -maxdepth 1 -type d ! -name '.tmp.*' -printf '%T@ %p\n' 2>/dev/null | sort -rn | tail -n +$(( ${AC_KEEP:-8} + 1 )) | cut -d' ' -f2- | while IFS= read -r acold; do rm -rf "$acold"; done
    return 0
}
