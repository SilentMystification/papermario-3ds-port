Model: Haiku (tools and docs, exact steps below). Start: main. Worktree build3ds/wt/ORCHCLEAN, branch ORCHCLEAN, PM_ROW=ORCHCLEAN PM_LANE=ORCHCLEAN.
# ORCHCLEAN: process cleanup (no game code). Do the items in order, one commit each, tool or doc files only.
1. 3ds/tools/wt_new.sh <id> [<from>]: creates build3ds/wt/<id> (branch <id>) from <from> (default main), runs
   `git -c protocol.file.allow=always submodule update --init libs/ctr-devkit`, copies the git-ignored generated files that a fresh worktree lacks
   (3ds/src/nd_pso_tab.c, 3ds/src/nd_imgfx_tab.c, 3ds/src/nd_gfx_tab.c: read build.sh for the full list of generated files and copy from the main
   folder if present, else say so). Host test 3ds/tests/host.d/wt_new.sh with a temp repo is optional; at least one run on a real id and `git status` clean.
   Add it to the coder rule in CLAUDE.md rule 8 (one sentence: use wt_new.sh).
2. bench.py: stale-build check BEFORE a run spends an Azahar start (read where STALE.txt is written and move or repeat the check ahead of the start).
   Host test where the code has one. Read bench.py only for this.
3. test_budget.csv and runs.jsonl dirty in worktrees blocking `git merge main` and merge_row: read bench.py and merge_row.sh and make the smallest
   change so a tool-written change to these two files never blocks a merge (for example merge_row and a new 3ds/tools/wt_sync.sh commit them as the
   tool wrote them with a fixed message before the merge). Never edit their content. Host test with a temp repo.
4. Docs: move finished plan pages (plan_*.md and design_*.md that describe merged work: check git log for each) to docs/handoff/archive/ with `git mv`.
   Do not move a page that a rule or a hook script names (grep the hooks, CLAUDE.md, orchestrator_rules.md first). List what moved in the commit.
5. CLAUDE.md rule 6 vs the orchestrator rule on foreground builds: write one line in CLAUDE.md rule 6: a build or host test that takes over 10 minutes goes
   to a background job and the coder ends the turn with the last line `waiting for <job>`; otherwise run in the foreground. Do NOT edit docs/handoff/orchestrator_rules.md
   CORE block or .claude/settings.json (hook config: the orchestrator asks the user).
Gate: `sh 3ds/tools/nd_host_test.sh` PASS, `sh 3ds/tools/rules_lint.sh` ok. No Azahar run. Hand back with commit hashes, one SubagentHandback.
