#!/bin/sh
# store_path.sh <runs.jsonl|test_budget.csv>: the absolute path of a bench store file in build3ds/store of the main folder.
# PIPE4 B: these files are untracked (git ignores build3ds/). One copy serves every worktree. The folder is made here.
# Usage: F=$(sh 3ds/tools/store_path.sh runs.jsonl)
set -u
case "${1:-}" in runs.jsonl|test_budget.csv) ;; *) echo "usage: sh 3ds/tools/store_path.sh runs.jsonl|test_budget.csv" >&2; exit 2 ;; esac
gcd=$(git rev-parse --path-format=absolute --git-common-dir 2>/dev/null) || { echo "store_path: not in a git repo" >&2; exit 2; }
d="$(dirname "$gcd")/build3ds/store"
mkdir -p "$d" && printf '%s/%s\n' "$d" "$1"
