# ws_FIREFX3 (Haiku): kkj_27 candle flames
Worktree: create build3ds/wt/FIREFX3 from main (branch FIREFX3). PM_ROW=FIREFX3 PM_LANE=FIREFX3. Read CLAUDE.md rules first.
User reports (FACT, never doubt):
- Peach castle tunnel kkj_27: candles are not lit, the flame is missing. Maybe the same class as the Dry Dry Ruins fire. Continue from branch FIREFX2 (97f2dd6f24) and docs/handoff/ws_FIREFX.md (candidate: missing TEXEL1 or aux tile bind, nd_model.c:337/:346). Delete ws_FIREFX.md when done.
Method: read the code to file, line and value (rule 1). Fix every path that can cause it. Host tests (nd_host) are the main proof; bench only as CLAUDE.md rule 3 says. No visual checks. On a gate fault hand back the exact output (rule 5). Commit changed files only. Hand back with one SubagentHandback. Do not edit docs/handoff/playtest_issues.md.
