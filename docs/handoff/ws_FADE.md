# ws_FADE (Haiku): level fade and background class
Worktree: create build3ds/wt/FADE from main (branch FADE). PM_ROW=FADE PM_LANE=FADE. Read CLAUDE.md rules first.
User reports (FACT, never doubt):
- Level fades are wrong: the background doors do not fade with the rest of the scene. The user saw it in several places and says other background faults exist. Find the ROOT CAUSE (background_gfx.c, pm_gpu.c, screen_overlays.c, fade code) and the same class of faults.
- Toad Town sewers: the background dims when an item is used, when an item block is hit, and sometimes at random while moving. Check if the same cause (background draw or dim state).
Method: read the code to file, line and value (rule 1). Fix every path that can cause it. Host tests (nd_host) are the main proof; bench only as CLAUDE.md rule 3 says. No visual checks. On a gate fault hand back the exact output (rule 5). Commit changed files only. Hand back with one SubagentHandback. Do not edit docs/handoff/playtest_issues.md.
