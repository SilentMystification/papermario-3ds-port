# ws_FLICKER (Haiku): flicker on bricks, flowers, cube
Worktree: create build3ds/wt/FLICKER from main (branch FLICKER). PM_ROW=FLICKER PM_LANE=FLICKER. Read CLAUDE.md rules first.
User reports (FACT, never doubt):
- tik_01 battle with Electro Blooper: the stage bricks flicker between 1x1 and 2x2.
- nok_02: flowers on some bushes flicker in and out instead of animating. The cube there flickers when moved.
Method: read the code to file, line and value (rule 1). Fix every path that can cause it. Host tests (nd_host) are the main proof; bench only as CLAUDE.md rule 3 says. No visual checks. On a gate fault hand back the exact output (rule 5). Commit changed files only. Hand back with one SubagentHandback. Do not edit docs/handoff/playtest_issues.md.
