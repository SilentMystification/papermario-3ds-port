# ws_KITKEY: post_merge basebin prebuild fails: build_key.py ls-tree "not a tree object" on the kit

Worktree: `sh 3ds/tools/wt_new.sh KITKEY main`. Haiku coder.
FACT: `merge_row.sh KITGUARD` was refused: postmerge_FAIL.txt, commit 592bd3faa0 (KITFIX merge), step 2, output build3ds/out/post_merge_592bd3faa0.txt. Last lines:
`build_key: git -C libs/ctr-devkit ls-tree failed: fatal: not a tree object` then `BUILD FAULT: build_key.py pre exit 1`, `basebin 592bd3faa: build.sh exit 1`.
FACT: the gitlink is 3e4aa8feb5 (branch ctrq-until in main's libs/ctr-devkit). The basebin lane is build3ds/lane-base_592bd3faa.
Task: read build_key.py (the ls-tree call), find to a file, line and value which kit hash and which git dir it uses and why the object is missing there (lane checkout kit store versus main store, or a ref name). Fix it (read the kit tree from main's module store, or fetch the commit). Test by running the failing step on 592bd3faa0 (the same command as post_merge step 2). Then run `sh 3ds/tools/postmerge_bg.sh --queue` so the check passes on a newer main commit and postmerge_FAIL.txt goes away by the tool (never edit it by hand). Add a host/shell test with a temp repo where the gitlink commit is only in the main store. Hand back once; delete this page in the commit.
