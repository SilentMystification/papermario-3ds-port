# ws_KITGUARD: a kit (submodule) commit must survive worktree cleanup

Worktree: `sh 3ds/tools/wt_new.sh KITGUARD main`. Haiku coder.
FACT: row CONSOLEQ1C made kit commit 980ccd6 in its worktree's own module store. merge_row.sh merged the gitlink, then removed the worktree. The object was lost; main was dirty until KITFIX (3e4aa8feb5) recreated it.
Task: in merge_row.sh (before any worktree removal) and in wt_new.sh: for each submodule gitlink that differs from main, fetch that commit into main's module store (`git -C <main>/<sub> fetch <wt>/<sub> <hash>` plus a branch `row-<ROW>`), and refuse the merge with a clear message if the object is not in main's store afterwards. Add a host or shell test with a temporary repo and submodule (seeded fault: no fetch -> test fails). Also make `wt_new.sh` not exit 128 when the submodule hash is missing in main (fall back to the base gitlink). Note in the commit. Delete this page in the commit. Hand back once.
