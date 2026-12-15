# ws_INTERP (Haiku): 60 fps interpolation gaps
Worktree: create build3ds/wt/INTERP from main (branch INTERP). PM_ROW=INTERP PM_LANE=INTERP. Read CLAUDE.md rules first.
User reports (FACT, never doubt):
- Mario entering a pipe is not motion interpolated and runs at 30 fps.
- Parakarry shell shot: the reticle and the aiming line are not motion interpolated to 60 fps.
Find why each object skips the interpolation path and fix each.
Method: read the code to file, line and value (rule 1). Fix every path that can cause it. Host tests (nd_host) are the main proof; bench only as CLAUDE.md rule 3 says. No visual checks. On a gate fault hand back the exact output (rule 5). Commit changed files only. Hand back with one SubagentHandback. Do not edit docs/handoff/playtest_issues.md.
