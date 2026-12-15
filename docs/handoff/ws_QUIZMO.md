# ws_QUIZMO (Haiku): Chuck Quizmo widescreen alignment
Worktree: create build3ds/wt/QUIZMO from main (branch QUIZMO). PM_ROW=QUIZMO PM_LANE=QUIZMO. Read CLAUDE.md rules first.
User report (FACT): the Chuck Quizmo circle or X is not aligned with widescreen enabled.
Method: read the code (Quizmo overlay draw, widescreen x offset or scale in the HUD or overlay path) to file, line and value. Fix every path. Host tests are the main proof. No visual checks. On a gate fault hand back the exact output. Commit changed files only. One SubagentHandback. Do not edit playtest_issues.md. If no cause is found quickly, hand back stuck with what you read.
