# ws_MACINT (Haiku): mac_02 house seam and interior background
Worktree: create build3ds/wt/MACINT from main (branch MACINT). PM_ROW=MACINT PM_LANE=MACINT. Read CLAUDE.md rules first.
User reports (FACT, never doubt):
- mac_02 inside Tayce T house: a seam shows.
- The inside of houses should black out the background. Check all interior maps for the same.
Method: read the code to file, line and value (rule 1). Fix every path that can cause it. Host tests (nd_host) are the main proof; bench only as CLAUDE.md rule 3 says. No visual checks. On a gate fault hand back the exact output (rule 5). Commit changed files only. Hand back with one SubagentHandback. Do not edit docs/handoff/playtest_issues.md.
